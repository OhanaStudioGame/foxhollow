package dev.foxhollow;

import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;

final class Settings {
    static final String[] SCALES = {"0.75", "1", "1.5", "2"};
    static final String[] ASPECTS = {"narrow", "wide", "full"};
    static final String[] GAME_LANGUAGES = {"fr", "en", "de", "it", "es"};
    static final String[] GAME_FLAGS = {"freeCamera", "cameraInvertX", "cameraInvertY", "fps"};
    static final String[] CAMERA_SPEEDS = {"0.5", "0.75", "1", "1.5", "2"};
    private final SharedPreferences preferences;

    Settings(Context context) {
        preferences = context.getSharedPreferences("settings", Context.MODE_PRIVATE);
    }

    int index(String key, int count, int fallback) {
        try {
            int value = preferences.getInt(key, fallback);
            return value >= 0 && value < count ? value : fallback;
        } catch (ClassCastException error) {
            return fallback;
        }
    }

    boolean flag(String key, boolean fallback) {
        try { return preferences.getBoolean(key, fallback); }
        catch (ClassCastException error) { return fallback; }
    }

    void put(String key, int value) { preferences.edit().putInt(key, value).apply(); }
    void put(String key, boolean value) { preferences.edit().putBoolean(key, value).apply(); }
    static java.util.Map<String, Integer> parse(java.util.List<String> lines) {
        java.util.Map<String, Integer> limits = new java.util.HashMap<>();
        for (String key : GAME_FLAGS) limits.put(key, 1);
        limits.put("cameraSpeed", CAMERA_SPEEDS.length - 1);
        limits.put("aspect", ASPECTS.length - 1);
        limits.put("volume", 100);
        java.util.Map<String, Integer> values = new java.util.HashMap<>();
        for (String line : lines) {
            int split = line.indexOf('=');
            if (split < 1) continue;
            Integer limit = limits.get(line.substring(0, split));
            if (limit == null) continue;
            try {
                int value = Integer.parseInt(line.substring(split + 1).trim());
                if (value >= 0 && value <= limit) values.put(line.substring(0, split), value);
            } catch (NumberFormatException ignored) {
            }
        }
        return values;
    }

    boolean importGame(java.io.File file) {
        if (!file.isFile()) return false;
        try {
            java.util.List<String> flags = java.util.Arrays.asList(GAME_FLAGS);
            for (java.util.Map.Entry<String, Integer> entry : parse(java.nio.file.Files.readAllLines(file.toPath())).entrySet()) {
                if (flags.contains(entry.getKey())) put(entry.getKey(), entry.getValue() == 1);
                else put(entry.getKey(), (int)entry.getValue());
            }
            return file.delete();
        } catch (java.io.IOException error) {
            return false;
        }
    }

    void reset() { preferences.edit().clear().apply(); }

    Intent gameIntent(Context context) {
        return new Intent(context, GameActivity.class)
            .putExtra("renderer", "opengles")
            .putExtra("scale", SCALES[index("scale", SCALES.length, 1)])
            .putExtra("aspect", ASPECTS[index("aspect", ASPECTS.length, 0)])
            .putExtra("gameLanguage", GAME_LANGUAGES[index("gameLanguage", GAME_LANGUAGES.length, 0)])
            .putExtra("volume", index("volume", 101, 100))
            .putExtra("vsync", flag("vsync", true))
            .putExtra("etc2", flag("etc2", true))
            .putExtra("freeCamera", flag("freeCamera", true))
            .putExtra("cameraSpeed", CAMERA_SPEEDS[index("cameraSpeed", CAMERA_SPEEDS.length, 2)])
            .putExtra("cameraInvertX", flag("cameraInvertX", false))
            .putExtra("cameraInvertY", flag("cameraInvertY", false))
            .putExtra("fps", flag("fps", false))
            .putExtra("touch", flag("touch", true))
            .putExtra("editor", flag("editor", false))
            .putExtra("keepScreenOn", flag("keepScreenOn", true));
    }
}
