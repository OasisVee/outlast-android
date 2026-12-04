package ch.plum.outlast;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.TypedValue;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;

/** Launcher screen: game data import, resolution & control presets, and launch. */
public class Launcher extends Activity {
    private static final int PICK_FOLDER = 1;

    static final String PREFS = "outlast";
    static final String PREF_RES_MODE = "res_mode";           // 0 = 1280x720, 1 = 1600x900, 2 = 1920x1080
    static final String PREF_SKIP_MOVIES = "skip_movies";
    static final String PREF_TOUCH_OVERLAY = "touch_overlay";

    private TextView status;
    private ProgressBar bar;
    private Button playBtn, importBtn;
    private GameImporter importer;
    private final Handler ui = new Handler(Looper.getMainLooper());

    static File importDir(Activity a) { return new File(a.getExternalFilesDir(null), "game"); }
    static File obbDir(Activity a)    { return a.getObbDir(); }
    static File userDir(Activity a)   { return new File(a.getExternalFilesDir(null), "user"); }

    static File gameDir(Activity a) {
        File imp = importDir(a);
        if (GameImporter.installed(imp)) return imp;
        File obb = obbDir(a);
        if (obb != null && GameImporter.installed(obb)) return obb;
        return imp;
    }

    private int dp(int v) {
        return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, getResources().getDisplayMetrics());
    }

    @Override protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (!isTaskRoot() && Intent.ACTION_MAIN.equals(getIntent().getAction())
                && getIntent().hasCategory(Intent.CATEGORY_LAUNCHER)) {
            finish();
            return;
        }
        importDir(this).mkdirs();
        userDir(this).mkdirs();

        SharedPreferences prefs = getSharedPreferences(PREFS, MODE_PRIVATE);

        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setPadding(dp(28), dp(22), dp(28), dp(28));
        col.setBackgroundColor(Color.rgb(12, 18, 14));

        TextView title = new TextView(this);
        title.setText(R.string.app_name);
        title.setTextColor(Color.rgb(142, 255, 130));
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 32);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        col.addView(title);

        TextView sub = new TextView(this);
        sub.setText(getString(R.string.launcher_subtitle, BuildConfig.VERSION_NAME));
        sub.setTextColor(Color.rgb(160, 195, 165));
        sub.setPadding(0, 0, 0, dp(14));
        col.addView(sub);

        status = new TextView(this);
        status.setTextColor(Color.rgb(225, 238, 228));
        status.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        status.setPadding(0, 0, 0, dp(8));
        col.addView(status);

        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(1000);
        bar.setVisibility(View.GONE);
        col.addView(bar, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(14)));

        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setPadding(0, dp(8), 0, 0);
        playBtn = new Button(this);
        playBtn.setText(R.string.btn_play);
        playBtn.setOnClickListener(v -> startGame());
        importBtn = new Button(this);
        importBtn.setText(R.string.btn_import);
        importBtn.setOnClickListener(v -> onImportClick());
        row.addView(playBtn);
        row.addView(importBtn);
        col.addView(row);

        // --- Render Resolution ---
        col.addView(sectionHeader(R.string.section_graphics));
        RadioGroup resGroup = new RadioGroup(this);
        resGroup.setOrientation(LinearLayout.VERTICAL);
        int[] resLabels = { R.string.res_perf, R.string.res_std, R.string.res_high };
        int curMode = prefs.getInt(PREF_RES_MODE, 0);
        for (int i = 0; i < resLabels.length; i++) {
            RadioButton rb = new RadioButton(this);
            rb.setId(2000 + i);
            rb.setText(resLabels[i]);
            rb.setTextColor(Color.rgb(218, 232, 220));
            rb.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
            resGroup.addView(rb);
        }
        resGroup.check(2000 + Math.max(0, Math.min(2, curMode)));
        resGroup.setOnCheckedChangeListener((g, id) ->
                prefs.edit().putInt(PREF_RES_MODE, Math.max(0, Math.min(2, id - 2000))).apply());
        col.addView(resGroup);

        // --- Options ---
        col.addView(sectionHeader(R.string.section_options));
        CheckBox skipMovies = new CheckBox(this);
        skipMovies.setText(R.string.opt_skip_movies);
        skipMovies.setTextColor(Color.rgb(218, 232, 220));
        skipMovies.setChecked(prefs.getBoolean(PREF_SKIP_MOVIES, false));
        skipMovies.setOnCheckedChangeListener((v, ch) -> prefs.edit().putBoolean(PREF_SKIP_MOVIES, ch).apply());
        col.addView(skipMovies);

        CheckBox touchCb = new CheckBox(this);
        touchCb.setText(R.string.opt_touch_controls);
        touchCb.setTextColor(Color.rgb(218, 232, 220));
        touchCb.setChecked(prefs.getBoolean(PREF_TOUCH_OVERLAY, true));
        touchCb.setOnCheckedChangeListener((v, ch) -> prefs.edit().putBoolean(PREF_TOUCH_OVERLAY, ch).apply());
        col.addView(touchCb);

        TextView pathHint = new TextView(this);
        pathHint.setText(getString(R.string.hint_path, importDir(this).getAbsolutePath()));
        pathHint.setTextColor(Color.rgb(130, 155, 136));
        pathHint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        pathHint.setPadding(0, dp(14), 0, dp(4));
        col.addView(pathHint);

        TextView ctrlHint = new TextView(this);
        ctrlHint.setText(R.string.hint_controls);
        ctrlHint.setTextColor(Color.rgb(130, 155, 136));
        ctrlHint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        col.addView(ctrlHint);

        ScrollView sv = new ScrollView(this);
        sv.setBackgroundColor(Color.rgb(12, 18, 14));
        sv.addView(col);
        setContentView(sv);
        refreshState();
    }

    private TextView sectionHeader(int resId) {
        TextView tv = new TextView(this);
        tv.setText(resId);
        tv.setTextColor(Color.rgb(142, 255, 130));
        tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setPadding(0, dp(16), 0, dp(6));
        return tv;
    }

    @Override protected void onResume() {
        super.onResume();
        if (importer == null) refreshState();
    }

    private void refreshState() {
        File gd = gameDir(this);
        boolean ok = GameImporter.installed(gd);
        playBtn.setEnabled(ok);
        status.setText(ok
                ? getString(R.string.status_ready, gd.getAbsolutePath())
                : getString(R.string.status_missing));
    }

    private void onImportClick() {
        if (importer != null) {
            importer.cancel();
            return;
        }
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        startActivityForResult(i, PICK_FOLDER);
    }

    @Override protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        if (req == PICK_FOLDER && res == RESULT_OK && data != null && data.getData() != null) {
            startImport(data.getData());
        }
    }

    private void startImport(Uri tree) {
        playBtn.setEnabled(false);
        importBtn.setText(R.string.btn_cancel);
        bar.setProgress(0);
        bar.setVisibility(View.VISIBLE);
        importer = new GameImporter(this, importDir(this), (label, done, total, bps) ->
                ui.post(() -> {
                    int pct = (int) Math.min(100L, (done * 100L) / Math.max(1L, total));
                    bar.setProgress((int) Math.min(1000L, (done * 1000L) / Math.max(1L, total)));
                    status.setText(getString(R.string.import_progress, label, pct, bps / 1e6));
                }));
        new Thread(() -> {
            GameImporter.Result r = importer.importTree(tree);
            ui.post(() -> {
                importer = null;
                bar.setVisibility(View.GONE);
                importBtn.setText(R.string.btn_import);
                status.setText(r.message);
                playBtn.setEnabled(GameImporter.installed(gameDir(this)));
            });
        }, "outlast-import").start();
    }

    private void startGame() {
        SharedPreferences prefs = getSharedPreferences(PREFS, MODE_PRIVATE);
        Intent i = new Intent(this, OutlastActivity.class);
        i.putExtra(PREF_RES_MODE, prefs.getInt(PREF_RES_MODE, 0));
        i.putExtra(PREF_SKIP_MOVIES, prefs.getBoolean(PREF_SKIP_MOVIES, false));
        i.putExtra(PREF_TOUCH_OVERLAY, prefs.getBoolean(PREF_TOUCH_OVERLAY, true));
        startActivity(i);
    }
}
