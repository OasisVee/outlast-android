package ch.plum.outlast;

import android.content.ContentResolver;
import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.StatFs;
import android.provider.DocumentsContract;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.RandomAccessFile;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * Copies the user's Linux Outlast installation (Binaries/Linux/OLGame.x86_64, Engine/, OLGame/)
 * into app-private external storage via Android's Storage Access Framework.
 *
 * The APK contains zero copyrighted game assets. Already-copied files of matching size are kept
 * so interrupted imports resume cleanly.
 */
final class GameImporter {
    interface Progress {
        void update(String label, long done, long total, long bytesPerSecond);
    }

    static final class Result {
        final boolean ok;
        final String message;
        Result(boolean ok, String message) {
            this.ok = ok;
            this.message = message;
        }
    }

    private final Context ctx;
    private final ContentResolver cr;
    private final File dest;
    private final Progress progress;
    private volatile boolean cancelled;
    private long done, total, t0, lastUi;
    private final byte[] buf = new byte[1 << 20];

    GameImporter(Context ctx, File dest, Progress progress) {
        this.ctx = ctx;
        this.cr = ctx.getContentResolver();
        this.dest = dest;
        this.progress = progress;
    }

    void cancel() { cancelled = true; }

    static File elfFile(File dir) {
        return new File(dir, "Binaries/Linux/OLGame.x86_64");
    }

    static boolean installed(File dir) {
        return elfFile(dir).isFile()
                && new File(dir, "Engine").isDirectory()
                && new File(dir, "OLGame").isDirectory();
    }

    /** Verifies Linux ELF64 + EM_X86_64 (62). */
    static boolean isElf64X86_64(File f) {
        try (RandomAccessFile rf = new RandomAccessFile(f, "r")) {
            if (rf.length() < 64) return false;
            if (rf.readUnsignedByte() != 0x7f || rf.readUnsignedByte() != 'E'
                    || rf.readUnsignedByte() != 'L' || rf.readUnsignedByte() != 'F') return false;
            int eiClass = rf.readUnsignedByte();
            int eiData = rf.readUnsignedByte();
            if (eiClass != 2 || eiData != 1) return false; // ELFCLASS64, little-endian
            rf.seek(18);
            int eMachine = rf.readUnsignedByte() | (rf.readUnsignedByte() << 8);
            return eMachine == 62; // EM_X86_64
        } catch (IOException e) {
            return false;
        }
    }

    static long freeBytes(File dir) {
        dir.mkdirs();
        return new StatFs(dir.getAbsolutePath()).getAvailableBytes();
    }

    private static final class Doc {
        String id;
        String relPath;
        long size;
    }

    private String findRootDocId(Uri tree, String docId, int depth) {
        boolean hasBin = false, hasEng = false, hasOl = false;
        List<String> subDirs = new ArrayList<>();
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, docId);
        try (Cursor c = cr.query(children, new String[] {
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE
        }, null, null, null)) {
            if (c == null) return null;
            while (c.moveToNext()) {
                String id = c.getString(0);
                String name = c.getString(1);
                String mime = c.getString(2);
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mime)) {
                    if ("Binaries".equalsIgnoreCase(name)) hasBin = true;
                    else if ("Engine".equalsIgnoreCase(name)) hasEng = true;
                    else if ("OLGame".equalsIgnoreCase(name)) hasOl = true;
                    else if (depth < 2) subDirs.add(id);
                }
            }
        }
        if (hasBin && hasEng && hasOl) return docId;
        for (String sub : subDirs) {
            String found = findRootDocId(tree, sub, depth + 1);
            if (found != null) return found;
        }
        return null;
    }

    private void collectDir(Uri tree, String docId, String prefix, List<Doc> out) {
        if (cancelled) return;
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, docId);
        try (Cursor c = cr.query(children, new String[] {
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE,
                DocumentsContract.Document.COLUMN_SIZE
        }, null, null, null)) {
            if (c == null) return;
            while (c.moveToNext() && !cancelled) {
                String id = c.getString(0);
                String name = c.getString(1);
                String mime = c.getString(2);
                long size = c.isNull(3) ? 0 : c.getLong(3);
                String rel = prefix.isEmpty() ? name : (prefix + "/" + name);
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mime)) {
                    // Only traverse Binaries/Linux (skip Binaries/Linux/lib), Engine/, and OLGame/
                    String lower = rel.toLowerCase(Locale.ROOT);
                    if (prefix.isEmpty()) {
                        if ("binaries".equals(lower) || "engine".equals(lower) || "olgame".equals(lower)) {
                            collectDir(tree, id, rel, out);
                        }
                    } else if ("binaries/linux/lib".equals(lower) || lower.startsWith("binaries/win")) {
                        continue;
                    } else {
                        collectDir(tree, id, rel, out);
                    }
                } else {
                    String lower = rel.toLowerCase(Locale.ROOT);
                    if (lower.startsWith("binaries/") && !lower.equals("binaries/linux/olgame.x86_64")) {
                        continue;
                    }
                    Doc d = new Doc();
                    d.id = id;
                    d.relPath = rel;
                    d.size = size;
                    out.add(d);
                }
            }
        }
    }

    Result importTree(Uri tree) {
        try {
            progress.update(ctx.getString(R.string.import_scanning), 0, 1, 0);
            String rootId = findRootDocId(tree, DocumentsContract.getTreeDocumentId(tree), 0);
            if (rootId == null) {
                return new Result(false, ctx.getString(R.string.import_err_missing));
            }
            List<Doc> files = new ArrayList<>();
            collectDir(tree, rootId, "", files);
            if (cancelled) {
                return new Result(false, ctx.getString(R.string.import_cancelled));
            }

            Doc elfDoc = null;
            for (Doc d : files) {
                if ("binaries/linux/olgame.x86_64".equals(d.relPath.toLowerCase(Locale.ROOT))) {
                    elfDoc = d;
                    break;
                }
            }
            if (elfDoc == null) {
                return new Result(false, ctx.getString(R.string.import_err_missing));
            }

            // Copy OLGame.x86_64 first so an invalid binary fails fast
            files.remove(elfDoc);
            files.add(0, elfDoc);

            total = 0;
            long need = 0;
            for (Doc d : files) {
                total += d.size;
                File out = new File(dest, d.relPath);
                if (!(out.isFile() && out.length() == d.size && d.size > 0)) {
                    need += d.size;
                }
            }
            long avail = freeBytes(dest);
            if (need > avail - (300L << 20)) {
                return new Result(false, ctx.getString(R.string.import_err_space, need / 1e9, avail / 1e9));
            }

            t0 = System.nanoTime();
            done = 0;
            for (Doc d : files) {
                if (cancelled) {
                    return new Result(false, ctx.getString(R.string.import_cancelled));
                }
                File out = new File(dest, d.relPath);
                File parent = out.getParentFile();
                if (parent != null) parent.mkdirs();

                if (out.isFile() && d.size > 0 && out.length() == d.size) {
                    done += d.size;
                    tick(out.getName());
                } else {
                    try (InputStream in = cr.openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree, d.id))) {
                        if (in == null) throw new IOException("openInputStream null: " + d.relPath);
                        copyStream(in, out, out.getName());
                    }
                }
                if (d == elfDoc) {
                    if (!isElf64X86_64(out)) {
                        out.delete();
                        return new Result(false, ctx.getString(R.string.import_err_not_elf));
                    }
                }
            }
            return new Result(true, ctx.getString(R.string.import_done, total / 1e9));
        } catch (Exception e) {
            return new Result(false, ctx.getString(R.string.import_failed,
                    e.getMessage() != null ? e.getMessage() : e.getClass().getSimpleName()));
        }
    }

    private void copyStream(InputStream in, File out, String name) throws IOException {
        File tmp = new File(out.getParentFile(), out.getName() + ".part");
        try (OutputStream os = new FileOutputStream(tmp)) {
            int n;
            while ((n = in.read(buf)) > 0) {
                if (cancelled) {
                    tmp.delete();
                    return;
                }
                os.write(buf, 0, n);
                done += n;
                tick(name);
            }
        }
        if (out.exists()) out.delete();
        if (!tmp.renameTo(out)) {
            throw new IOException("rename failed: " + out.getName());
        }
    }

    private void tick(String name) {
        long now = System.nanoTime();
        if (now - lastUi < 120_000_000L && done < total) return;
        lastUi = now;
        double sec = Math.max(0.05, (now - t0) / 1e9);
        progress.update(name, done, Math.max(1L, total), (long) (done / sec));
    }
}
