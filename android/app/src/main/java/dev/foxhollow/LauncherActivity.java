package dev.foxhollow;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.os.SystemClock;
import android.system.Os;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.TextView;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.IntConsumer;

public final class LauncherActivity extends Activity {
    private static final int PICK_DISC = 1;
    private static final int PICK_BACKGROUND = 2;
    private static final int EXPORT_SAVES = 3;
    private static final int IMPORT_SAVES = 4;
    private static final int IMPORT_TEXTURES = 5;
    private static final int HOME = 0;
    private static final int GRAPHICS = 1;
    private static final int SOUND = 2;
    private static final int CONTROLS = 3;
    private static final int SAVES = 4;
    private static final String[] LANGUAGES = {"en", "ru", "fr"};
    private static final int[] TAB_IDS = {R.id.tab_home, R.id.tab_graphics, R.id.tab_sound, R.id.tab_controls,
        R.id.tab_saves, R.id.tab_advanced};
    private static final int[] TAB_LABELS = {R.string.tab_home, R.string.graphics, R.string.tab_sound,
        R.string.tab_controls, R.string.tab_saves, R.string.tab_advanced};
    private static final int[] PROFILE_SCALES = {0, 1, 3};
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private volatile boolean cancelImport;
    private boolean importing;
    private Settings settings;
    private boolean checkingUpdates;
    private boolean loadingLogs;
    private boolean busy;
    private volatile boolean cancelTextures;
    private boolean importingTextures;
    private String texturesProgress;
    private int tab;
    private LinearLayout rows;
    private NovaSceneView scene;

    @Override
    protected void attachBaseContext(android.content.Context base) {
        android.content.res.Configuration config = new android.content.res.Configuration(base.getResources().getConfiguration());
        config.setLocale(new java.util.Locale(LANGUAGES[languageIndex(base)]));
        super.attachBaseContext(base.createConfigurationContext(config));
    }

    static String languageCode(android.content.Context context) { return LANGUAGES[languageIndex(context)]; }

    private static int languageIndex(android.content.Context context) {
        try {
            int value = context.getSharedPreferences("launcher", MODE_PRIVATE).getInt("language", 2);
            return value >= 0 && value < LANGUAGES.length ? value : 2;
        } catch (ClassCastException exception) {
            return 2;
        }
    }

    @Override
    protected void onCreate(Bundle state) {
        Diagnostics.start(this, "launcher");
        super.onCreate(state);
        if (android.os.Build.VERSION.SDK_INT >= 30) getWindow().setDecorFitsSystemWindows(false);
        settings = new Settings(this);
        settings.importGame(new File(getFilesDir(), "game-settings.txt"));
        if (state != null) tab = Math.max(HOME, Math.min(TAB_IDS.length - 1, state.getInt("tab")));
        worker.execute(() -> {
            File[] files = getFilesDir().listFiles();
            if (files != null) for (File file : files) {
                if (file.getName().startsWith("disc-") && file.getName().endsWith(".import")) file.delete();
            }
            TexturePack.clean(getFilesDir());
        });
        showLauncher();
        String noticeKey = "notice_" + languageIndex(this);
        if (!getSharedPreferences("launcher", MODE_PRIVATE).getBoolean(noticeKey, false)) {
            showCommunity();
            getSharedPreferences("launcher", MODE_PRIVATE).edit().putBoolean(noticeKey, true).apply();
        }
    }

    private void showLauncher() {
        setContentView(R.layout.launcher);
        hideBars();
        scene = findViewById(R.id.scene);
        rows = findViewById(R.id.rows);
        View content = findViewById(R.id.content);
        int side = NovaStyle.dp(this, 28);
        content.setOnApplyWindowInsetsListener((view, insets) -> {
            android.view.DisplayCutout cutout = insets.getDisplayCutout();
            int left = cutout == null ? 0 : cutout.getSafeInsetLeft();
            int right = cutout == null ? 0 : cutout.getSafeInsetRight();
            view.setPadding(Math.max(side, left), 0, Math.max(side, right), 0);
            return insets;
        });
        LinearLayout tabs = findViewById(R.id.tabs);
        for (int i = 0; i < TAB_IDS.length; ++i) {
            int index = i;
            Button button = new Button(this, null, 0);
            button.setId(TAB_IDS[i]);
            button.setText(TAB_LABELS[i]);
            button.setTextSize(14);
            button.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
            NovaStyle.button(button, 0, 0xFFC4DCD8, 0, 10, 10);
            button.setPadding(NovaStyle.dp(this, 12), 0, NovaStyle.dp(this, 12), 0);
            button.setFocusable(true);
            button.setClickable(true);
            button.setOnClickListener(view -> showTab(index));
            tabs.addView(button, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, NovaStyle.dp(this, 44)));
        }
        Button play = findViewById(R.id.play);
        NovaStyle.button(play, NovaStyle.AMBER, 0xFF1B1204, 0, 30, 10);
        play.setOnClickListener(view -> {
            if (new File(getFilesDir(), "disc.img").isFile()) {
                try {
                    TexturePack.setEnabled(getFilesDir(), settings.flag("textures", true));
                } catch (IOException exception) {
                    error(getString(R.string.io_error));
                    return;
                }
                NovaStyle.enable(view, false);
                startActivity(settings.gameIntent(this));
            }
        });
        Button disc = findViewById(R.id.import_disc);
        NovaStyle.button(disc, 0xFF0B242B, NovaStyle.TEXT, NovaStyle.OUTLINE, 22, 8);
        disc.setOnClickListener(view -> choose());
        Button cancel = findViewById(R.id.import_cancel);
        NovaStyle.button(cancel, 0xFF0B242B, NovaStyle.TEXT, NovaStyle.OUTLINE, 22, 8);
        cancel.setOnClickListener(view -> cancelImport = true);
        Button background = findViewById(R.id.background);
        NovaStyle.button(background, 0xFF0B242B, NovaStyle.TEXT, NovaStyle.OUTLINE, 10, 10);
        background.setOnClickListener(view -> open("image/*", PICK_BACKGROUND));
        Button remove = findViewById(R.id.background_remove);
        NovaStyle.button(remove, NovaStyle.SURFACE, NovaStyle.TEXT, 0, 10, 10);
        remove.setOnClickListener(view -> {
            wallpaperFile().delete();
            showWallpaper(null);
        });
        showTab(tab);
        updateStatus();
        loadWallpaper();
    }

    private void hideBars() {
        if (android.os.Build.VERSION.SDK_INT >= 30) {
            android.view.WindowInsetsController controller = getWindow().getDecorView().getWindowInsetsController();
            if (controller == null) return;
            controller.setSystemBarsBehavior(android.view.WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            controller.hide(android.view.WindowInsets.Type.systemBars());
        } else {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }

    @Override
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) hideBars();
    }

    @Override
    protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putInt("tab", tab);
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        int step = event.getKeyCode() == KeyEvent.KEYCODE_BUTTON_L1 ? -1
            : event.getKeyCode() == KeyEvent.KEYCODE_BUTTON_R1 ? 1 : 0;
        if (step == 0) return super.dispatchKeyEvent(event);
        if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
            showTab((tab + step + TAB_IDS.length) % TAB_IDS.length);
            findViewById(TAB_IDS[tab]).requestFocus();
        }
        return true;
    }

    @Override
    public void onBackPressed() {
        if (tab == HOME) super.onBackPressed();
        else showTab(HOME);
    }

    private void showTab(int index) {
        tab = index;
        for (int i = 0; i < TAB_IDS.length; ++i) findViewById(TAB_IDS[i]).setSelected(i == index);
        findViewById(R.id.home).setVisibility(index == HOME ? View.VISIBLE : View.GONE);
        findViewById(R.id.panel).setVisibility(index == HOME ? View.GONE : View.VISIBLE);
        scene.setPanel(index != HOME);
        rows.removeAllViews();
        if (index == HOME) {
            showProfiles(findViewById(R.id.profiles));
            return;
        }
        findViewById(R.id.panel).scrollTo(0, 0);
        TextView title = new TextView(this);
        title.setText(TAB_LABELS[index]);
        title.setTextSize(25);
        title.setTextColor(NovaStyle.TEXT);
        title.setTypeface(getResources().getFont(R.font.oxanium_bold));
        title.setPadding(0, NovaStyle.dp(this, 6), 0, NovaStyle.dp(this, 4));
        rows.addView(title);
        if (index == GRAPHICS) showGraphics();
        else if (index == SOUND) showSound();
        else if (index == CONTROLS) showControls();
        else if (index == SAVES) showSaves();
        else showAdvanced();
    }

    private void showProfiles(LinearLayout target) {
        int scale = settings.index("scale", Settings.SCALES.length, 1);
        int selected = scale == 0 ? 0 : scale == 1 ? 1 : scale == 3 ? 2 : -1;
        segments(target, new String[] {getString(R.string.profile_eco), getString(R.string.profile_balanced),
            getString(R.string.profile_quality)}, selected, value -> {
                settings.put("scale", PROFILE_SCALES[value]);
                if (tab == GRAPHICS) selectSegment(findViewById(R.id.render_scale), PROFILE_SCALES[value]);
            });
    }

    private void showGraphics() {
        LinearLayout profiles = controls();
        showProfiles(profiles);
        row(getString(R.string.profile), getString(R.string.profile_hint), profiles);
        LinearLayout scale = controls();
        scale.setId(R.id.render_scale);
        segments(scale, new String[] {"0.75×", "1×", "1.5×", "2×"}, settings.index("scale", Settings.SCALES.length, 1), value -> {
            settings.put("scale", value);
            selectSegment(profiles, value == 0 ? 0 : value == 1 ? 1 : value == 3 ? 2 : -1);
        });
        row(getString(R.string.resolution), getString(R.string.resolution_hint), scale);
        LinearLayout aspect = controls();
        segments(aspect, new String[] {"4:3", "16:9", getString(R.string.aspect_full)}, settings.index("aspect", Settings.ASPECTS.length, 0),
            value -> settings.put("aspect", value));
        row(getString(R.string.aspect), getString(R.string.aspect_hint), aspect);
        toggle(R.id.fps, R.string.fps, R.string.fps_hint, "fps", false);
        showTextures();
        note(R.string.performance_note);
    }

    private void showTextures() {
        LinearLayout target = controls();
        if (importingTextures) {
            Button cancel = pill(getString(R.string.import_cancel));
            cancel.setOnClickListener(view -> cancelTextures = true);
            addPill(target, cancel);
        } else {
            Button choose = pill(getString(R.string.saves_import));
            choose.setOnClickListener(view -> {
                if (gameRunning()) error(getString(R.string.saves_running));
                else open("*/*", IMPORT_TEXTURES);
            });
            NovaStyle.enable(choose, !importing && !busy);
            addPill(target, choose);
            if (TexturePack.installed(getFilesDir())) {
                Button remove = pill(getString(R.string.background_remove));
                remove.setOnClickListener(view -> {
                    if (gameRunning()) error(getString(R.string.saves_running));
                    else if (!importing && !busy) confirm(this::removeTextures);
                });
                NovaStyle.enable(remove, !importing && !busy);
                addPill(target, remove);
            }
        }
        int count = TexturePack.count(getFilesDir());
        String hint = importingTextures ? texturesProgress
            : count == 0 ? getString(R.string.textures_missing) : getString(R.string.textures_ready, count);
        TextView title = row(getString(R.string.textures), hint, target);
        ((ViewGroup)title.getParent()).getChildAt(1).setId(R.id.textures_status);
        if (!importingTextures && count > 0)
            toggle(R.id.textures, R.string.textures_enabled, R.string.textures_enabled_hint, "textures", true);
    }

    private void refreshGraphics() {
        if (tab == GRAPHICS) showTab(GRAPHICS);
        updateStatus();
    }

    private void removeTextures() {
        busy = true;
        refreshGraphics();
        worker.execute(() -> {
            boolean removed = TexturePack.remove(getFilesDir());
            runOnUiThread(() -> {
                busy = false;
                if (isFinishing() || isDestroyed()) return;
                refreshGraphics();
                if (!removed) error(getString(R.string.io_error));
            });
        });
    }

    private void importTextures(Uri uri) {
        busy = true;
        importingTextures = true;
        cancelTextures = false;
        texturesProgress = getString(R.string.textures_progress, 0, 0);
        refreshGraphics();
        worker.execute(() -> {
            String message = getString(R.string.textures_invalid);
            int imported = 0;
            long[] last = {0};
            java.io.File copy = new java.io.File(getCacheDir(), "textures.zip");
            try (java.io.FileInputStream input = openSeekable(uri, copy)) {
                imported = TexturePack.install(input.getChannel(), getFilesDir(), (count, bytes) -> {
                    long now = SystemClock.elapsedRealtime();
                    if (now - last[0] < 250) return;
                    last[0] = now;
                    int megabytes = (int)(bytes / (1024 * 1024));
                    runOnUiThread(() -> {
                        if (isDestroyed()) return;
                        texturesProgress = getString(R.string.textures_progress, count, megabytes);
                        TextView status = findViewById(R.id.textures_status);
                        if (status != null) status.setText(texturesProgress);
                    });
                }, () -> cancelTextures || Thread.currentThread().isInterrupted());
            } catch (java.util.concurrent.CancellationException exception) {
                message = null;
            } catch (TexturePack.NoSpaceException exception) {
                message = getString(R.string.textures_space);
            } catch (Archive.NotZipException exception) {
                message = getString(R.string.textures_not_zip);
            } catch (Archive.DamagedException exception) {
                message = getString(R.string.textures_damaged);
            } catch (Archive.MethodException exception) {
                message = exception.method == Archive.ENCRYPTED ? getString(R.string.textures_locked)
                    : getString(R.string.textures_method, exception.method);
            } catch (IOException | RuntimeException exception) {
                android.util.Log.w("Foxhollow", "textures", exception);
                message += "\n" + exception;
            }
            copy.delete();
            int count = imported;
            String failure = message;
            runOnUiThread(() -> {
                busy = false;
                importingTextures = false;
                if (isFinishing() || isDestroyed()) return;
                if (count > 0) settings.put("textures", true);
                refreshGraphics();
                if (count > 0) error(getString(R.string.textures_ready, count));
                else if (failure != null) error(failure);
            });
        });
    }

    private java.io.FileInputStream openSeekable(Uri uri, java.io.File copy) throws IOException {
        android.os.ParcelFileDescriptor descriptor = getContentResolver().openFileDescriptor(uri, "r");
        if (descriptor == null) throw new IOException();
        java.io.FileInputStream input = new android.os.ParcelFileDescriptor.AutoCloseInputStream(descriptor);
        try {
            if (input.getChannel().size() > 0) {
                input.getChannel().position(0);
                return input;
            }
        } catch (IOException exception) {
            android.util.Log.w("Foxhollow", "textures", exception);
        }
        try (InputStream source = input; java.io.FileOutputStream output = new java.io.FileOutputStream(copy)) {
            byte[] buffer = new byte[262144];
            for (int length; (length = source.read(buffer)) != -1;) {
                if (cancelTextures) throw new java.util.concurrent.CancellationException();
                if (copy.getUsableSpace() < 512L * 1024 * 1024) throw new TexturePack.NoSpaceException();
                output.write(buffer, 0, length);
            }
        }
        return new java.io.FileInputStream(copy);
    }

    private void showSound() {
        SeekBar volume = new SeekBar(this);
        volume.setId(R.id.volume);
        volume.setMax(100);
        volume.setProgress(settings.index("volume", 101, 100));
        volume.setProgressTintList(android.content.res.ColorStateList.valueOf(NovaStyle.TEAL));
        volume.setThumbTintList(android.content.res.ColorStateList.valueOf(NovaStyle.AMBER));
        LinearLayout holder = controls();
        holder.addView(volume, new LinearLayout.LayoutParams(NovaStyle.dp(this, 280), NovaStyle.dp(this, 48)));
        TextView label = row(getString(R.string.volume, volume.getProgress()), getString(R.string.volume_hint), holder);
        volume.setContentDescription(getString(R.string.volume_hint));
        volume.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar bar, int value, boolean fromUser) {
                label.setText(getString(R.string.volume, value));
                if (fromUser) settings.put("volume", value);
            }
            public void onStartTrackingTouch(SeekBar bar) {}
            public void onStopTrackingTouch(SeekBar bar) {}
        });
        LinearLayout language = controls();
        segments(language, new String[] {"FR", "EN", "DE", "IT", "ES"},
            settings.index("gameLanguage", Settings.GAME_LANGUAGES.length, 0), value -> settings.put("gameLanguage", value));
        row(getString(R.string.game_language), getString(R.string.game_language_hint), language);
    }

    private void showControls() {
        toggle(R.id.free_camera, R.string.free_camera, R.string.free_camera_hint, "freeCamera", true);
        LinearLayout speed = controls();
        segments(speed, new String[] {"0.5×", "0.75×", "1×", "1.5×", "2×"},
            settings.index("cameraSpeed", Settings.CAMERA_SPEEDS.length, 2), value -> settings.put("cameraSpeed", value));
        row(getString(R.string.camera_speed), getString(R.string.camera_speed_hint), speed);
        toggle(R.id.camera_invert_x, R.string.camera_invert_x, R.string.camera_invert_x_hint, "cameraInvertX", false);
        toggle(R.id.camera_invert_y, R.string.camera_invert_y, R.string.camera_invert_y_hint, "cameraInvertY", false);
        toggle(R.id.touch, R.string.touch, R.string.touch_hint, "touch", true);
        toggle(R.id.touch_editor, R.string.touch_editor, R.string.touch_editor_hint, "editor", false);
        toggle(R.id.keep_screen_on, R.string.keep_screen_on, R.string.keep_screen_on_hint, "keepScreenOn", true);
        action(R.id.touch_reset, R.string.touch_reset, R.string.touch_reset_hint, R.string.reset, () -> confirm(() -> {
            File file = new File(getFilesDir(), "touch.json");
            if (file.exists() && !file.delete()) error(getString(R.string.io_error));
        }));
    }

    private void showSaves() {
        action(R.id.saves_export, R.string.saves_export, R.string.saves_export_hint, R.string.saves_export, () -> {
            if (gameRunning()) error(getString(R.string.saves_running));
            else if (!SaveArchive.exists(getFilesDir())) error(getString(R.string.saves_missing));
            else {
                String date = new java.text.SimpleDateFormat("yyyy-MM-dd", java.util.Locale.ROOT).format(new java.util.Date());
                launch(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                    .setType("application/zip").putExtra(Intent.EXTRA_TITLE, "ohana-nova-saves-" + date + ".zip"), EXPORT_SAVES);
            }
        });
        action(R.id.saves_import, R.string.saves_import, R.string.saves_import_hint, R.string.saves_import, () -> {
            if (gameRunning()) error(getString(R.string.saves_running));
            else open("*/*", IMPORT_SAVES);
        });
    }

    private void showAdvanced() {
        LinearLayout language = controls();
        segments(language, getResources().getStringArray(R.array.language_labels), languageIndex(this), value -> {
            if (value == languageIndex(this) || importing || busy) return;
            getSharedPreferences("launcher", MODE_PRIVATE).edit().putInt("language", value).apply();
            recreate();
        });
        language.setId(R.id.language);
        row(getString(R.string.language), getString(R.string.language_hint), language);
        toggle(R.id.vsync, R.string.vsync, R.string.vsync_hint, "vsync", true);
        toggle(R.id.etc2, R.string.etc2, R.string.etc2_note, "etc2", true);
        action(R.id.check_updates, R.string.check_updates, R.string.updates_hint, R.string.open, this::checkUpdates);
        action(R.id.logs, R.string.logs, R.string.logs_hint, R.string.open, this::showLogs);
        action(R.id.cache_clear, R.string.cache_clear, R.string.cache_hint, R.string.clear, () -> confirm(() -> {
            if (!deleteChildren(getCacheDir())) error(getString(R.string.io_error));
        }));
        action(R.id.settings_reset, R.string.settings_reset, R.string.settings_reset_hint, R.string.reset, () -> confirm(() -> {
            settings.reset();
            showTab(tab);
        }));
        action(R.id.about, R.string.about, R.string.about_hint, R.string.open, this::showCommunity);
        note(R.string.legal);
        note(R.string.public_signing_notice);
        updateStatus();
    }

    private LinearLayout controls() {
        LinearLayout layout = new LinearLayout(this);
        layout.setGravity(android.view.Gravity.CENTER_VERTICAL);
        return layout;
    }

    private Button pill(String label) {
        Button button = new Button(this, null, 0);
        button.setText(label);
        button.setTextSize(14);
        button.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        button.setFocusable(true);
        button.setClickable(true);
        NovaStyle.button(button, NovaStyle.SURFACE, NovaStyle.TEXT, 0, 10, 10);
        button.setMinimumWidth(NovaStyle.dp(this, 48));
        int padding = NovaStyle.dp(this, 14);
        button.setPadding(padding, 0, padding, 0);
        return button;
    }

    private void addPill(LinearLayout target, Button button) {
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, NovaStyle.dp(this, 44));
        if (target.getChildCount() > 0) params.setMarginStart(NovaStyle.dp(this, 5));
        target.addView(button, params);
    }

    private void segments(LinearLayout target, String[] labels, int selected, IntConsumer action) {
        target.removeAllViews();
        for (int i = 0; i < labels.length; ++i) {
            int index = i;
            Button button = pill(labels[i]);
            button.setOnClickListener(view -> {
                selectSegment(target, index);
                action.accept(index);
            });
            addPill(target, button);
        }
        selectSegment(target, selected);
    }

    private static void selectSegment(LinearLayout target, int selected) {
        if (target == null) return;
        for (int i = 0; i < target.getChildCount(); ++i) target.getChildAt(i).setSelected(i == selected);
    }

    private TextView row(String label, String hint, View control) {
        LinearLayout row = controls();
        row.setMinimumHeight(NovaStyle.dp(this, 58));
        row.setPadding(0, NovaStyle.dp(this, 6), 0, NovaStyle.dp(this, 6));
        LinearLayout words = new LinearLayout(this);
        words.setOrientation(LinearLayout.VERTICAL);
        TextView title = new TextView(this);
        title.setText(label);
        title.setTextSize(15);
        title.setTextColor(NovaStyle.TEXT);
        title.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        words.addView(title);
        TextView detail = new TextView(this);
        detail.setText(hint);
        detail.setTextSize(12.5f);
        detail.setTextColor(NovaStyle.MUTED);
        words.addView(detail);
        row.addView(words, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        params.setMarginStart(NovaStyle.dp(this, 16));
        row.addView(control, params);
        rows.addView(row);
        View line = new View(this);
        line.setBackgroundColor(0xFF21454B);
        rows.addView(line, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, NovaStyle.dp(this, 1)));
        return title;
    }

    private void toggle(int id, int label, int hint, String key, boolean fallback) {
        LinearLayout target = controls();
        target.setId(id);
        segments(target, new String[] {getString(R.string.yes), getString(R.string.no)},
            settings.flag(key, fallback) ? 0 : 1, value -> settings.put(key, value == 0));
        for (int i = 0; i < 2; ++i) target.getChildAt(i).setContentDescription(
            getString(label) + ", " + getString(i == 0 ? R.string.yes : R.string.no));
        row(getString(label), getString(hint), target);
    }

    private void action(int id, int label, int hint, int button, Runnable action) {
        LinearLayout target = controls();
        Button view = pill(getString(button));
        view.setId(id);
        view.setContentDescription(getString(label));
        view.setOnClickListener(clicked -> { if (!importing && !busy) action.run(); });
        addPill(target, view);
        row(getString(label), getString(hint), target);
    }

    private void note(int text) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextSize(12.5f);
        view.setTextColor(NovaStyle.MUTED);
        view.setPadding(0, NovaStyle.dp(this, 10), 0, NovaStyle.dp(this, 4));
        rows.addView(view);
    }

    private File wallpaperFile() {
        return new File(getFilesDir(), "launcher-background.jpg");
    }

    private void showWallpaper(android.graphics.Bitmap bitmap) {
        scene.setWallpaper(bitmap);
        findViewById(R.id.background_remove).setVisibility(bitmap == null ? View.GONE : View.VISIBLE);
    }

    private android.graphics.Bitmap decode(android.graphics.ImageDecoder.Source source) throws IOException {
        return android.graphics.ImageDecoder.decodeBitmap(source, (decoder, info, origin) -> {
            decoder.setAllocator(android.graphics.ImageDecoder.ALLOCATOR_SOFTWARE);
            int largest = Math.max(info.getSize().getWidth(), info.getSize().getHeight());
            decoder.setTargetSampleSize(Math.max(1, (largest + 3199) / 3200));
        });
    }

    private void loadWallpaper() {
        showWallpaper(null);
        File file = wallpaperFile();
        worker.execute(() -> {
            if (!file.isFile()) return;
            try {
                android.graphics.Bitmap bitmap = decode(android.graphics.ImageDecoder.createSource(file));
                runOnUiThread(() -> { if (!isDestroyed()) showWallpaper(bitmap); });
            } catch (IOException exception) {
                file.delete();
            }
        });
    }

    private void saveWallpaper(Uri uri) {
        busy = true;
        updateStatus();
        worker.execute(() -> {
            android.graphics.Bitmap bitmap = null;
            File temporary = new File(getFilesDir(), "launcher-background.pending");
            try {
                android.graphics.Bitmap decoded = decode(android.graphics.ImageDecoder.createSource(getContentResolver(), uri));
                try (FileOutputStream output = new FileOutputStream(temporary)) {
                    if (!decoded.compress(android.graphics.Bitmap.CompressFormat.JPEG, 92, output)) throw new IOException();
                }
                if (!temporary.renameTo(wallpaperFile())) throw new IOException();
                bitmap = decoded;
            } catch (IOException | RuntimeException exception) {
                android.util.Log.w("Foxhollow", "background", exception);
            } finally {
                temporary.delete();
            }
            android.graphics.Bitmap result = bitmap;
            runOnUiThread(() -> {
                busy = false;
                if (isFinishing() || isDestroyed()) return;
                updateStatus();
                if (result != null) showWallpaper(result);
                else error(getString(R.string.background_error));
            });
        });
    }

    private boolean gameRunning() {
        android.app.ActivityManager manager = (android.app.ActivityManager)getSystemService(ACTIVITY_SERVICE);
        java.util.List<android.app.ActivityManager.RunningAppProcessInfo> processes = manager.getRunningAppProcesses();
        if (processes != null) for (android.app.ActivityManager.RunningAppProcessInfo process : processes)
            if (process.processName.equals(getPackageName() + ":game")) return true;
        return false;
    }

    private void transferSaves(Uri uri, boolean export) {
        if (gameRunning()) {
            error(getString(R.string.saves_running));
            return;
        }
        busy = true;
        updateStatus();
        worker.execute(() -> {
            boolean success = false;
            try {
                if (export) {
                    try (OutputStream output = getContentResolver().openOutputStream(uri, "wt")) {
                        if (output == null) throw new IOException();
                        SaveArchive.write(getFilesDir(), output);
                    }
                } else {
                    try (InputStream input = getContentResolver().openInputStream(uri)) {
                        if (input == null) throw new IOException();
                        SaveArchive.restore(input, getFilesDir());
                    }
                }
                success = true;
            } catch (IOException | RuntimeException exception) {
                android.util.Log.w("Foxhollow", "saves", exception);
            }
            int message = success ? (export ? R.string.saves_exported : R.string.saves_imported)
                : export ? R.string.io_error : R.string.saves_invalid;
            runOnUiThread(() -> {
                busy = false;
                if (isFinishing() || isDestroyed()) return;
                updateStatus();
                error(getString(message));
            });
        });
    }

    private void showLogs() {
        if (loadingLogs || importing) return;
        loadingLogs = true;
        updateStatus();
        worker.execute(() -> {
            Diagnostics.captureLogcat(this);
            String report = LogFiles.report(Diagnostics.directory(this), Diagnostics.header(this));
            String concise = LogFiles.conciseReport(Diagnostics.directory(this), Diagnostics.header(this));
            runOnUiThread(() -> {
                loadingLogs = false;
                if (isFinishing() || isDestroyed()) return;
                updateStatus();
                android.widget.ScrollView scroll = new android.widget.ScrollView(this);
                TextView text = new TextView(this);
                text.setText(LogFiles.copyText(concise, getString(R.string.logs_truncated)));
                text.setTextIsSelectable(true);
                text.setTypeface(android.graphics.Typeface.MONOSPACE);
                text.setTextSize(12);
                int padding = (int)(16 * getResources().getDisplayMetrics().density);
                text.setPadding(padding, padding, padding, padding);
                scroll.addView(text);
                AlertDialog dialog = new AlertDialog.Builder(this).setTitle(R.string.logs)
                    .setMessage(R.string.logs_privacy).setView(scroll)
                    .setPositiveButton(R.string.logs_copy, null)
                    .setNeutralButton(R.string.logs_share, null)
                    .setNegativeButton(R.string.close, null).create();
                dialog.setOnShowListener(visible -> {
                    dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(button -> {
                        android.content.ClipboardManager clipboard = (android.content.ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
                        android.content.ClipData clip = android.content.ClipData.newPlainText("Foxhollow logs",
                            LogFiles.copyText(concise, getString(R.string.logs_truncated)));
                        android.os.PersistableBundle extras = new android.os.PersistableBundle();
                        extras.putBoolean("android.content.extra.IS_SENSITIVE", true);
                        clip.getDescription().setExtras(extras);
                        clipboard.setPrimaryClip(clip);
                        android.widget.Toast.makeText(this, R.string.logs_copied, android.widget.Toast.LENGTH_SHORT).show();
                    });
                    dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(button -> shareLogs(report));
                    if (dialog.getWindow() != null) dialog.getWindow().setLayout(
                        (int)(getResources().getDisplayMetrics().widthPixels * .95f),
                        (int)(getResources().getDisplayMetrics().heightPixels * .85f));
                });
                dialog.show();
            });
        });
    }

    private void shareLogs(String report) {
        try {
            File directory = new File(getCacheDir(), "shared-logs");
            if (!directory.isDirectory() && !directory.mkdirs()) throw new java.io.IOException();
            File[] old = directory.listFiles();
            if (old != null) {
                java.util.Arrays.sort(old, java.util.Comparator.comparingLong(File::lastModified));
                for (int i = 0; i < old.length - 3; ++i) if (old[i].isFile()) old[i].delete();
            }
            File file = File.createTempFile("foxhollow-", ".txt", directory);
            try (FileOutputStream output = new FileOutputStream(file)) {
                output.write(report.getBytes(java.nio.charset.StandardCharsets.UTF_8));
            }
            Uri uri = androidx.core.content.FileProvider.getUriForFile(this, getPackageName() + ".logs", file);
            Intent share = new Intent(Intent.ACTION_SEND).setType("text/plain")
                .putExtra(Intent.EXTRA_STREAM, uri).putExtra(Intent.EXTRA_SUBJECT, "Foxhollow logs")
                .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            share.setClipData(android.content.ClipData.newUri(getContentResolver(), "Foxhollow logs", uri));
            startActivity(Intent.createChooser(share, getString(R.string.logs_share)));
        } catch (java.io.IOException | android.content.ActivityNotFoundException error) {
            error(getString(R.string.logs_error));
        }
    }

    private void openLink(String url) {
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        } catch (android.content.ActivityNotFoundException exception) {
            error(getString(R.string.link_error));
        }
    }

    private void showCommunity() {
        new AlertDialog.Builder(this).setTitle(R.string.about).setMessage(R.string.community_message)
            .setPositiveButton(R.string.telegram, (dialog, which) -> openLink("https://t.me/player1444ports"))
            .setNeutralButton(R.string.upstream, (dialog, which) -> openLink("https://github.com/JackPriceBurns/foxhollow"))
            .setNegativeButton(R.string.close, null).show();
    }

    private void checkUpdates() {
        if (checkingUpdates || importing) return;
        checkingUpdates = true;
        updateStatus();
        worker.execute(() -> {
            String tag = null;
            String releaseUrl = null;
            int result = R.string.updates_error;
            javax.net.ssl.HttpsURLConnection connection = null;
            try {
                connection = (javax.net.ssl.HttpsURLConnection)new java.net.URL(
                    "https://api.github.com/repos/OhanaStudioGame/foxhollow/releases/latest").openConnection();
                connection.setConnectTimeout(10000);
                connection.setReadTimeout(10000);
                connection.setRequestProperty("Accept", "application/vnd.github+json");
                connection.setRequestProperty("User-Agent", "Foxhollow-Android");
                connection.setRequestProperty("X-GitHub-Api-Version", "2022-11-28");
                int status = connection.getResponseCode();
                if (status == 404) {
                    result = R.string.no_releases;
                } else if (status == 200) {
                    try (InputStream input = connection.getInputStream();
                         java.io.ByteArrayOutputStream output = new java.io.ByteArrayOutputStream()) {
                        byte[] buffer = new byte[8192];
                        int length;
                        while ((length = input.read(buffer)) != -1) {
                            if (Thread.currentThread().isInterrupted() || output.size() + length > 2 * 1024 * 1024)
                                throw new java.io.IOException();
                            output.write(buffer, 0, length);
                        }
                        org.json.JSONObject release = new org.json.JSONObject(output.toString("UTF-8"));
                        String candidate = release.getString("html_url");
                        if (!candidate.startsWith("https://github.com/OhanaStudioGame/foxhollow/releases/tag/"))
                            throw new java.io.IOException();
                        tag = release.getString("tag_name");
                        releaseUrl = candidate;
                        result = R.string.latest_release;
                    }
                }
            } catch (Exception exception) {
                result = R.string.updates_error;
            } finally {
                if (connection != null) connection.disconnect();
            }
            final int messageId = result;
            final String version = tag;
            final String url = releaseUrl;
            runOnUiThread(() -> {
                if (isFinishing() || isDestroyed()) return;
                checkingUpdates = false;
                updateStatus();
                String message = getString(messageId);
                if (messageId == R.string.latest_release) {
                    String installed;
                    try { installed = getPackageManager().getPackageInfo(getPackageName(), 0).versionName; }
                    catch (android.content.pm.PackageManager.NameNotFoundException exception) { installed = "?"; }
                    message = version.replaceFirst("^v", "").equals(installed)
                        ? getString(R.string.up_to_date, version) : getString(R.string.latest_release, version, installed);
                }
                AlertDialog.Builder dialog = new AlertDialog.Builder(this).setTitle(R.string.check_updates)
                    .setMessage(message).setNegativeButton(R.string.close, null);
                if (url != null) dialog.setPositiveButton(R.string.open_release, (window, which) -> openLink(url));
                dialog.show();
            });
        });
    }

    private void confirm(Runnable action) {
        new AlertDialog.Builder(this).setMessage(R.string.confirm)
            .setNegativeButton(android.R.string.cancel, null)
            .setPositiveButton(android.R.string.ok, (dialog, which) -> action.run()).show();
    }

    private void error(String message) {
        if (!isFinishing() && !isDestroyed()) new AlertDialog.Builder(this).setMessage(message)
            .setPositiveButton(android.R.string.ok, null).show();
    }

    private static boolean deleteChildren(File root) {
        File[] files = root.listFiles();
        if (files == null) return false;
        boolean ok = true;
        for (File file : files) {
            if (!java.nio.file.Files.isSymbolicLink(file.toPath()) && file.isDirectory()) ok &= deleteChildren(file);
            ok &= file.delete();
        }
        return ok;
    }

    private void updateStatus() {
        File disc = new File(getFilesDir(), "disc.img");
        boolean ready = disc.isFile();
        boolean free = !importing && !busy;
        if (free) getWindow().clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        Button logs = findViewById(R.id.logs);
        if (logs != null) {
            NovaStyle.enable(logs, free && !loadingLogs);
            Button updates = findViewById(R.id.check_updates);
            NovaStyle.enable(updates, free && !checkingUpdates);
            logs.setText(loadingLogs ? R.string.logs_loading : R.string.open);
            updates.setText(checkingUpdates ? R.string.checking_updates : R.string.open);
        }
        NovaStyle.enable(findViewById(R.id.play), free && ready);
        NovaStyle.enable(findViewById(R.id.background), free);
        NovaStyle.enable(findViewById(R.id.background_remove), free);
        Button change = findViewById(R.id.import_disc);
        NovaStyle.enable(change, free);
        change.setText(ready ? R.string.disc_change : R.string.import_disc);
        change.setVisibility(importing ? View.GONE : View.VISIBLE);
        findViewById(R.id.import_progress).setVisibility(importing ? View.VISIBLE : View.GONE);
        findViewById(R.id.import_cancel).setVisibility(importing ? View.VISIBLE : View.GONE);
        findViewById(R.id.pad_hint).setVisibility(padConnected() ? View.VISIBLE : View.INVISIBLE);
        if (!importing) ((TextView)findViewById(R.id.disc_status)).setText(ready
            ? getString(R.string.disc_ready, android.text.format.Formatter.formatFileSize(this, disc.length()))
            : getString(R.string.disc_missing));
    }

    private static boolean padConnected() {
        for (int id : android.view.InputDevice.getDeviceIds()) {
            android.view.InputDevice device = android.view.InputDevice.getDevice(id);
            if (device != null && !device.isVirtual()
                && device.supportsSource(android.view.InputDevice.SOURCE_GAMEPAD)) return true;
        }
        return false;
    }

    private void open(String type, int request) {
        launch(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType(type), request);
    }

    private void launch(Intent intent, int request) {
        if (importing || busy) return;
        try {
            startActivityForResult(intent, request);
        } catch (android.content.ActivityNotFoundException exception) {
            error(getString(R.string.link_error));
        }
    }

    private void choose() {
        open("*/*", PICK_DISC);
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (importing || busy || result != RESULT_OK || data == null || data.getData() == null) return;
        if (request == PICK_BACKGROUND) {
            saveWallpaper(data.getData());
            return;
        }
        if (request == IMPORT_TEXTURES) {
            importTextures(data.getData());
            return;
        }
        if (request == EXPORT_SAVES) {
            transferSaves(data.getData(), true);
            return;
        }
        if (request == IMPORT_SAVES) {
            Uri archive = data.getData();
            new AlertDialog.Builder(this).setMessage(R.string.saves_confirm)
                .setNegativeButton(android.R.string.cancel, null)
                .setPositiveButton(android.R.string.ok, (dialog, which) -> transferSaves(archive, false)).show();
            return;
        }
        if (request != PICK_DISC) return;
        importing = true;
        updateStatus();
        Uri uri = data.getData();
        cancelImport = false;
        worker.submit(() -> {
            File temporary = null;
            String failure = null;
            try {
                temporary = File.createTempFile("disc-", ".import", getFilesDir());
                try (InputStream input = getContentResolver().openInputStream(uri);
                     FileOutputStream output = new FileOutputStream(temporary)) {
                    if (input == null) throw new java.io.IOException();
                    byte[] buffer = new byte[1024 * 1024];
                    long total = 0, lastProgress = 0;
                    int length;
                    while ((length = input.read(buffer)) != -1) {
                        if (cancelImport || Thread.currentThread().isInterrupted()) throw new InterruptedException();
                        output.write(buffer, 0, length);
                        total += length;
                        long now = SystemClock.elapsedRealtime();
                        if (now - lastProgress >= 250) {
                            lastProgress = now;
                            long copied = total / (1024 * 1024);
                            runOnUiThread(() -> {
                                if (!isDestroyed()) ((TextView)findViewById(R.id.disc_status))
                                    .setText(getString(R.string.import_progress, copied));
                            });
                        }
                    }
                    output.getFD().sync();
                }
                DiscImage.validate(temporary);
                if (cancelImport || Thread.currentThread().isInterrupted()) throw new InterruptedException();
                Os.rename(temporary.getAbsolutePath(), new File(getFilesDir(), "disc.img").getAbsolutePath());
            } catch (InterruptedException interrupted) {
                Thread.currentThread().interrupt();
            } catch (Exception exception) {
                failure = exception.toString();
            } finally {
                if (temporary != null) temporary.delete();
            }
            String finalFailure = failure;
            runOnUiThread(() -> {
                importing = false;
                if (!isDestroyed() && !isFinishing()) {
                    updateStatus();
                    if (finalFailure != null) error(getString(R.string.import_error, finalFailure));
                }
            });
        });
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (settings == null) return;
        if (settings.importGame(new File(getFilesDir(), "game-settings.txt"))) showTab(tab);
        updateStatus();
    }

    @Override
    protected void onDestroy() {
        cancelImport = true;
        cancelTextures = true;
        worker.shutdownNow();
        super.onDestroy();
    }
}
