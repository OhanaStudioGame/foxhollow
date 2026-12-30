package dev.foxhollow;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;
import org.junit.Rule;
import org.junit.Test;
import org.junit.rules.TemporaryFolder;
import static org.junit.Assert.*;

public final class SaveArchiveTest {
    @Rule public TemporaryFolder folder = new TemporaryFolder();

    private static byte[] card(int value) {
        byte[] data = new byte[16384];
        java.util.Arrays.fill(data, (byte)value);
        return data;
    }

    private static byte[] zip(String name, byte[] data) throws IOException {
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        try (ZipOutputStream zip = new ZipOutputStream(output)) {
            zip.putNextEntry(new ZipEntry(name));
            zip.write(data);
            zip.closeEntry();
        }
        return output.toByteArray();
    }

    private static byte[] read(File directory, String name) throws IOException {
        return Files.readAllBytes(new File(directory, name).toPath());
    }

    private static void put(File directory, String name, byte[] data) throws IOException {
        Files.write(new File(directory, name).toPath(), data);
    }

    @Test public void roundTripKeepsBackup() throws IOException {
        File first = folder.newFolder("first");
        File second = folder.newFolder("second");
        put(first, SaveArchive.CARD, card(1));
        put(first, SaveArchive.AUTOSAVE, new byte[] {1, 2, 3});
        put(first, "quicksave-0.bin", new byte[] {4, 5});
        put(first, "quicksave-2-4.bin", new byte[] {6});
        put(second, SaveArchive.CARD, card(9));
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        SaveArchive.write(first, output);
        SaveArchive.restore(new ByteArrayInputStream(output.toByteArray()), second);
        assertArrayEquals(card(1), read(second, SaveArchive.CARD));
        assertArrayEquals(new byte[] {1, 2, 3}, read(second, SaveArchive.AUTOSAVE));
        assertArrayEquals(new byte[] {4, 5}, read(second, "quicksave-0.bin"));
        assertArrayEquals(new byte[] {6}, read(second, "quicksave-2-4.bin"));
        assertArrayEquals(card(9), read(new File(second, SaveArchive.BACKUP), SaveArchive.CARD));
    }

    @Test public void invalidArchivesLeaveSavesUntouched() throws IOException {
        File directory = folder.newFolder("saves");
        put(directory, SaveArchive.CARD, card(4));
        for (byte[] data : new byte[][] {new byte[0], {1, 2, 3}, zip("../memorycard.raw", card(5)),
            zip(SaveArchive.CARD, new byte[7]), zip(SaveArchive.AUTOSAVE, card(6))}) {
            assertThrows(IOException.class, () -> SaveArchive.restore(new ByteArrayInputStream(data), directory));
            assertArrayEquals(card(4), read(directory, SaveArchive.CARD));
            assertEquals(1, directory.list().length);
        }
    }
}
