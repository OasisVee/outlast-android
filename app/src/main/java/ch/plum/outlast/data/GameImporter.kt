package ch.plum.outlast.data

import android.content.ContentResolver
import android.content.Context
import android.net.Uri
import android.os.StatFs
import android.provider.DocumentsContract
import ch.plum.outlast.R
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.withContext
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.io.InputStream
import java.io.RandomAccessFile
import java.util.Locale

data class ImportProgress(
    val currentFile: String,
    val bytesDone: Long,
    val bytesTotal: Long,
    val bytesPerSecond: Long
) {
    val percent: Int
        get() = ((bytesDone * 100L) / bytesTotal.coerceAtLeast(1L)).toInt().coerceIn(0, 100)

    val fraction: Float
        get() = (bytesDone.toDouble() / bytesTotal.coerceAtLeast(1L).toDouble()).toFloat().coerceIn(0f, 1f)

    val megabytesPerSecond: Double
        get() = bytesPerSecond / 1_000_000.0
}

data class ImportResult(
    val ok: Boolean,
    val message: String
)

data class PeSummary(
    val isValidX64: Boolean,
    val entryPointHex: String,
    val sectionCount: Int,
    val fileSizeBytes: Long
)

/**
 * Copies the user's Windows x64 Outlast installation (Binaries/Win64/OLGame.exe, Engine/, OLGame/)
 * into app-private external storage via Android's Storage Access Framework.
 *
 * Already-copied files of matching size are preserved so interrupted imports resume cleanly.
 */
class GameImporter(
    private val context: Context,
    private val destDir: File
) {
    private data class DocEntry(
        val id: String,
        val relPath: String,
        val size: Long
    )

    private val resolver: ContentResolver = context.contentResolver
    private val buffer = ByteArray(1 shl 20)
    private var bytesDone = 0L
    private var bytesTotal = 0L
    private var startNs = 0L
    private var lastUiNs = 0L

    suspend fun importTree(
        treeUri: Uri,
        onProgress: (ImportProgress) -> Unit
    ): ImportResult = withContext(Dispatchers.IO) {
        try {
            onProgress(ImportProgress(context.getString(R.string.import_scanning), 0L, 1L, 0L))

            val treeDocId = DocumentsContract.getTreeDocumentId(treeUri)
            val rootId = findRootDocId(treeUri, treeDocId, depth = 0)
                ?: return@withContext ImportResult(false, context.getString(R.string.import_err_missing))

            val files = mutableListOf<DocEntry>()
            collectDir(treeUri, rootId, prefix = "", out = files)

            val exeIndex = files.indexOfFirst {
                it.relPath.lowercase(Locale.ROOT) == "binaries/win64/olgame.exe"
            }
            if (exeIndex < 0) {
                return@withContext ImportResult(false, context.getString(R.string.import_err_missing))
            }

            // Copy OLGame.exe first so an invalid binary fails fast.
            val exeDoc = files.removeAt(exeIndex)
            files.add(0, exeDoc)

            bytesTotal = 0L
            var bytesNeeded = 0L
            for (doc in files) {
                bytesTotal += doc.size
                val target = File(destDir, doc.relPath)
                if (!(target.isFile && target.length() == doc.size && doc.size > 0L)) {
                    bytesNeeded += doc.size
                }
            }

            val available = freeBytes(destDir)
            val reserveBytes = 300L shl 20
            if (bytesNeeded > available - reserveBytes) {
                return@withContext ImportResult(
                    false,
                    context.getString(
                        R.string.import_err_space,
                        bytesNeeded / 1e9,
                        available / 1e9
                    )
                )
            }

            startNs = System.nanoTime()
            lastUiNs = 0L
            bytesDone = 0L

            for (doc in files) {
                currentCoroutineContext().ensureActive()
                val outFile = File(destDir, doc.relPath)
                outFile.parentFile?.mkdirs()

                if (outFile.isFile && doc.size > 0L && outFile.length() == doc.size) {
                    bytesDone += doc.size
                    emitTick(outFile.name, onProgress)
                } else {
                    val docUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, doc.id)
                    resolver.openInputStream(docUri)?.use { input ->
                        copyStream(input, outFile, onProgress)
                    } ?: throw IOException("openInputStream null: ${doc.relPath}")
                }

                if (doc == exeDoc && !isPe64X86_64(outFile)) {
                    outFile.delete()
                    return@withContext ImportResult(
                        false,
                        context.getString(R.string.import_err_not_pe)
                    )
                }
            }

            ImportResult(true, context.getString(R.string.import_done, bytesTotal / 1e9))
        } catch (ce: kotlinx.coroutines.CancellationException) {
            throw ce
        } catch (e: Exception) {
            ImportResult(
                false,
                context.getString(
                    R.string.import_failed,
                    e.message ?: e.javaClass.simpleName
                )
            )
        }
    }

    private fun findRootDocId(treeUri: Uri, docId: String, depth: Int): String? {
        var hasBin = false
        var hasEng = false
        var hasOl = false
        val subDirs = mutableListOf<String>()

        val childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, docId)
        resolver.query(
            childrenUri,
            arrayOf(
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE
            ),
            null,
            null,
            null
        )?.use { cursor ->
            while (cursor.moveToNext()) {
                val id = cursor.getString(0) ?: continue
                val name = cursor.getString(1) ?: continue
                val mime = cursor.getString(2)
                if (mime == DocumentsContract.Document.MIME_TYPE_DIR) {
                    when {
                        name.equals("Binaries", ignoreCase = true) -> hasBin = true
                        name.equals("Engine", ignoreCase = true) -> hasEng = true
                        name.equals("OLGame", ignoreCase = true) -> hasOl = true
                        depth < 2 -> subDirs.add(id)
                    }
                }
            }
        }

        if (hasBin && hasEng && hasOl) return docId
        for (subId in subDirs) {
            val found = findRootDocId(treeUri, subId, depth + 1)
            if (found != null) return found
        }
        return null
    }

    private suspend fun collectDir(
        treeUri: Uri,
        docId: String,
        prefix: String,
        out: MutableList<DocEntry>
    ) {
        currentCoroutineContext().ensureActive()
        val childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, docId)
        resolver.query(
            childrenUri,
            arrayOf(
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE,
                DocumentsContract.Document.COLUMN_SIZE
            ),
            null,
            null,
            null
        )?.use { cursor ->
            while (cursor.moveToNext()) {
                currentCoroutineContext().ensureActive()
                val id = cursor.getString(0) ?: continue
                val name = cursor.getString(1) ?: continue
                val mime = cursor.getString(2)
                val size = if (cursor.isNull(3)) 0L else cursor.getLong(3)
                val rel = if (prefix.isEmpty()) name else "$prefix/$name"
                val lower = rel.lowercase(Locale.ROOT)

                if (mime == DocumentsContract.Document.MIME_TYPE_DIR) {
                    if (prefix.isEmpty()) {
                        if (lower == "binaries" || lower == "engine" || lower == "olgame") {
                            collectDir(treeUri, id, rel, out)
                        }
                    } else if (!lower.startsWith("binaries/linux") &&
                        !lower.startsWith("binaries/win32") &&
                        !lower.startsWith("binaries/mac")
                    ) {
                        collectDir(treeUri, id, rel, out)
                    }
                } else {
                    if (lower.startsWith("binaries/") && !lower.startsWith("binaries/win64/")) {
                        continue
                    }
                    out.add(DocEntry(id = id, relPath = rel, size = size))
                }
            }
        }
    }

    private suspend fun copyStream(
        input: InputStream,
        outFile: File,
        onProgress: (ImportProgress) -> Unit
    ) {
        val tmp = File(outFile.parentFile, "${outFile.name}.part")
        try {
            FileOutputStream(tmp).use { output ->
                while (true) {
                    currentCoroutineContext().ensureActive()
                    val n = input.read(buffer)
                    if (n <= 0) break
                    output.write(buffer, 0, n)
                    bytesDone += n
                    emitTick(outFile.name, onProgress)
                }
            }
            if (outFile.exists()) outFile.delete()
            if (!tmp.renameTo(outFile)) {
                throw IOException("rename failed: ${outFile.name}")
            }
        } catch (t: Throwable) {
            tmp.delete()
            throw t
        }
    }

    private fun emitTick(fileName: String, onProgress: (ImportProgress) -> Unit) {
        val now = System.nanoTime()
        if (now - lastUiNs < 100_000_000L && bytesDone < bytesTotal) return
        lastUiNs = now
        val elapsedSec = ((now - startNs) / 1e9).coerceAtLeast(0.05)
        val bps = (bytesDone / elapsedSec).toLong()
        onProgress(
            ImportProgress(
                currentFile = fileName,
                bytesDone = bytesDone,
                bytesTotal = bytesTotal.coerceAtLeast(1L),
                bytesPerSecond = bps
            )
        )
    }

    companion object {
        fun exeFile(dir: File): File = File(dir, "Binaries/Win64/OLGame.exe")

        fun isInstalled(dir: File): Boolean =
            exeFile(dir).isFile &&
                File(dir, "Engine").isDirectory &&
                File(dir, "OLGame").isDirectory

        fun freeBytes(dir: File): Long {
            dir.mkdirs()
            return StatFs(dir.absolutePath).availableBytes
        }

        fun isPe64X86_64(file: File): Boolean = inspectPe(file)?.isValidX64 == true

        fun inspectPe(file: File): PeSummary? {
            if (!file.isFile) return null
            return try {
                RandomAccessFile(file, "r").use { rf ->
                    val len = rf.length()
                    if (len < 0x40) return null
                    // DOS header magic: "MZ"
                    if (rf.readUnsignedByte() != 'M'.code || rf.readUnsignedByte() != 'Z'.code) {
                        return PeSummary(false, "0", 0, len)
                    }
                    rf.seek(0x3C)
                    val peOffset = readU32LE(rf)
                    if (peOffset < 0x40 || peOffset + 24L + 40L > len) {
                        return PeSummary(false, "0", 0, len)
                    }
                    // PE signature: "PE\0\0"
                    rf.seek(peOffset)
                    if (rf.readUnsignedByte() != 'P'.code ||
                        rf.readUnsignedByte() != 'E'.code ||
                        rf.readUnsignedByte() != 0 ||
                        rf.readUnsignedByte() != 0
                    ) {
                        return PeSummary(false, "0", 0, len)
                    }
                    val machine = readU16LE(rf)
                    val numberOfSections = readU16LE(rf)
                    rf.seek(peOffset + 20)
                    val sizeOfOptionalHeader = readU16LE(rf)
                    if (sizeOfOptionalHeader < 24 || peOffset + 24L + sizeOfOptionalHeader > len) {
                        return PeSummary(false, "0", numberOfSections, len)
                    }
                    rf.seek(peOffset + 24)
                    val optionalMagic = readU16LE(rf)
                    rf.seek(peOffset + 24 + 16)
                    val entryRva = readU32LE(rf)
                    val isWin64Pe = (machine == 0x8664) && (optionalMagic == 0x020B)
                    PeSummary(
                        isValidX64 = isWin64Pe,
                        entryPointHex = entryRva.toULong().toString(16),
                        sectionCount = numberOfSections,
                        fileSizeBytes = len
                    )
                }
            } catch (_: IOException) {
                null
            }
        }

        private fun readU16LE(rf: RandomAccessFile): Int =
            rf.readUnsignedByte() or (rf.readUnsignedByte() shl 8)

        private fun readU32LE(rf: RandomAccessFile): Long {
            val b0 = rf.readUnsignedByte().toLong()
            val b1 = rf.readUnsignedByte().toLong()
            val b2 = rf.readUnsignedByte().toLong()
            val b3 = rf.readUnsignedByte().toLong()
            return b0 or (b1 shl 8) or (b2 shl 16) or (b3 shl 24)
        }
    }
}
