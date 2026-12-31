package dev.foxhollow;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.HashSet;
import java.util.Locale;
import java.util.Set;
import java.util.concurrent.CancellationException;
import java.util.function.BooleanSupplier;
import java.util.regex.Pattern;

final class TexturePack {
    interface Progress { void update(int count, long bytes); }

    static final class NoSpaceException extends IOException {}

    private static final Pattern NAME = Pattern.compile("tex1_[0-9a-z_$]+\\.(png|dds)", Pattern.CASE_INSENSITIVE);
    private static final long RESERVE = 512L * 1024 * 1024;
    private static final long ENTRY_LIMIT = 256L * 1024 * 1024;

    private TexturePack() {}

    private static File root(File files) { return new File(files, "mods/ohana-textures"); }
    private static File pending(File files) { return new File(files, "mods/.ohana-textures"); }

    static boolean installed(File files) { return new File(root(files), "mod.json").isFile(); }

    static int count(File files) {
        if (!installed(files)) return 0;
        String[] names = new File(root(files), "textures").list();
        return names == null ? 0 : names.length;
    }

    static void clean(File files) { delete(pending(files)); }
    static boolean remove(File files) { return delete(root(files)); }

    static void setEnabled(File files, boolean enabled) throws IOException {
        if (installed(files)) describe(root(files), enabled);
    }

    static int install(FileChannel source, File files, Progress progress, BooleanSupplier cancelled) throws IOException {
        File work = pending(files);
        delete(work);
        File textures = new File(work, "textures");
        Files.createDirectories(textures.toPath());
        Set<String> names = new HashSet<>();
        IOException refused = null;
        long total = 0;
        boolean complete = false;
        try {
            Archive archive = new Archive(source);
            for (Archive.Entry entry : archive.entries) {
                if (cancelled.getAsBoolean()) throw new CancellationException();
                String name = entry.name.replace('\\', '/');
                name = name.substring(name.lastIndexOf('/') + 1);
                if (!NAME.matcher(name).matches() || entry.size > ENTRY_LIMIT) continue;
                if (names.contains(name.toLowerCase(Locale.ROOT))) continue;
                if (work.getUsableSpace() < RESERVE) throw new NoSpaceException();
                File target = new File(textures, name);
                try (FileOutputStream output = new FileOutputStream(target)) {
                    archive.extract(entry, output);
                } catch (Archive.MethodException | Archive.DamagedException exception) {
                    if (refused == null) refused = exception;
                    delete(target);
                    continue;
                }
                names.add(name.toLowerCase(Locale.ROOT));
                total += entry.size;
                progress.update(names.size(), total);
            }
            if (names.isEmpty()) throw refused != null ? refused : new IOException("textures");
            describe(work, true);
            File target = root(files);
            if (target.exists() && !delete(target)) throw new IOException("delete");
            if (!work.renameTo(target)) throw new IOException("rename");
            complete = true;
            return names.size();
        } finally {
            if (!complete) delete(work);
        }
    }

    private static void describe(File directory, boolean enabled) throws IOException {
        String text = "{\"id\":\"ohana.textures\",\"name\":\"HD textures\",\"enabled\":" + enabled + "}";
        Files.write(new File(directory, "mod.json").toPath(), text.getBytes(StandardCharsets.UTF_8));
    }

    private static boolean delete(File file) {
        if (!Files.isSymbolicLink(file.toPath())) {
            File[] children = file.listFiles();
            if (children != null) for (File child : children) delete(child);
        }
        return !file.exists() || file.delete();
    }
}
