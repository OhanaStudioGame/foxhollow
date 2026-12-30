package dev.foxhollow;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.HashSet;
import java.util.Set;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

final class SaveArchive {
    static final String CARD = "memorycard.raw";
    static final String AUTOSAVE = "autosave.bin";
    static final String BACKUP = "save-backup";
    private static final String[] NAMES = {CARD, AUTOSAVE,
        "quicksave-0.bin", "quicksave-0-2.bin", "quicksave-0-3.bin", "quicksave-0-4.bin",
        "quicksave-1.bin", "quicksave-1-2.bin", "quicksave-1-3.bin", "quicksave-1-4.bin",
        "quicksave-2.bin", "quicksave-2-2.bin", "quicksave-2-3.bin", "quicksave-2-4.bin"};
    private static final long LIMIT = 64L * 1024 * 1024;

    private SaveArchive() {}

    static boolean exists(File directory) {
        return new File(directory, CARD).isFile();
    }

    static void write(File directory, OutputStream target) throws IOException {
        if (!exists(directory)) throw new IOException(CARD);
        try (ZipOutputStream zip = new ZipOutputStream(target)) {
            for (String name : NAMES) {
                File file = new File(directory, name);
                if (!file.isFile()) continue;
                zip.putNextEntry(new ZipEntry(name));
                Files.copy(file.toPath(), zip);
                zip.closeEntry();
            }
        }
    }

    static void restore(InputStream source, File directory) throws IOException {
        Set<String> found = new HashSet<>();
        try {
            try (ZipInputStream zip = new ZipInputStream(source)) {
                ZipEntry entry;
                while ((entry = zip.getNextEntry()) != null) {
                    String name = entry.getName();
                    if (!java.util.Arrays.asList(NAMES).contains(name)) continue;
                    if (!found.add(name)) throw new IOException(name);
                    extract(zip, pending(directory, name));
                }
            }
            long size = pending(directory, CARD).length();
            if (!found.contains(CARD) || size == 0 || size % 8192 != 0) throw new IOException(CARD);
            backup(directory);
            for (String name : NAMES) {
                File current = new File(directory, name);
                if (found.contains(name)) Files.move(pending(directory, name).toPath(), current.toPath(), StandardCopyOption.REPLACE_EXISTING);
                else Files.deleteIfExists(current.toPath());
            }
        } finally {
            for (String name : NAMES) Files.deleteIfExists(pending(directory, name).toPath());
        }
    }

    private static File pending(File directory, String name) {
        return new File(directory, name + ".pending");
    }

    private static void extract(InputStream input, File target) throws IOException {
        try (FileOutputStream output = new FileOutputStream(target)) {
            byte[] buffer = new byte[65536];
            long total = 0;
            int length;
            while ((length = input.read(buffer)) != -1) {
                total += length;
                if (total > LIMIT) throw new IOException(target.getName());
                output.write(buffer, 0, length);
            }
            output.getFD().sync();
        }
    }

    private static void backup(File directory) throws IOException {
        if (!exists(directory)) return;
        File folder = new File(directory, BACKUP);
        Files.createDirectories(folder.toPath());
        for (String name : NAMES) {
            File current = new File(directory, name);
            File copy = new File(folder, name);
            if (current.isFile()) Files.copy(current.toPath(), copy.toPath(), StandardCopyOption.REPLACE_EXISTING);
            else Files.deleteIfExists(copy.toPath());
        }
    }
}
