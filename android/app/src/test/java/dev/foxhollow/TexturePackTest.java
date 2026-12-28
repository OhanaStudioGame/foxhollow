package dev.foxhollow;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.concurrent.CancellationException;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;
import org.junit.Rule;
import org.junit.Test;
import org.junit.rules.TemporaryFolder;
import static org.junit.Assert.*;

public final class TexturePackTest {
    @Rule public TemporaryFolder folder = new TemporaryFolder();

    private static ByteArrayInputStream zip(String... names) throws IOException {
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        try (ZipOutputStream zip = new ZipOutputStream(output)) {
            for (String name : names) {
                zip.putNextEntry(new ZipEntry(name));
                zip.write(new byte[] {1, 2, 3});
                zip.closeEntry();
            }
        }
        return new ByteArrayInputStream(output.toByteArray());
    }

    @Test public void installsOnlyTextures() throws IOException {
        File files = folder.newFolder();
        int count = TexturePack.install(zip("pack/a/tex1_64x64_0123456789abcdef_14.dds", "../../tex1_8x8_$_6.png",
            "b/TEX1_64x64_0123456789ABCDEF_14.DDS", "readme.txt", "lib/mod.so"), files, (done, bytes) -> {}, () -> false);
        assertEquals(2, count);
        assertEquals(2, TexturePack.count(files));
        assertArrayEquals(new String[] {"mods"}, files.list());
        TexturePack.setEnabled(files, false);
        String manifest = new String(Files.readAllBytes(new File(files, "mods/ohana-textures/mod.json").toPath()));
        assertTrue(manifest.contains("\"enabled\":false"));
        assertTrue(TexturePack.remove(files));
        assertFalse(TexturePack.installed(files));
    }

    @Test public void failedImportKeepsCurrentPack() throws IOException {
        File files = folder.newFolder();
        TexturePack.install(zip("tex1_8x8_00_6.png"), files, (done, bytes) -> {}, () -> false);
        assertThrows(IOException.class, () -> TexturePack.install(zip("readme.txt"), files, (done, bytes) -> {}, () -> false));
        assertThrows(CancellationException.class,
            () -> TexturePack.install(zip("tex1_8x8_01_6.png"), files, (done, bytes) -> {}, () -> true));
        assertEquals(1, TexturePack.count(files));
        assertEquals(1, new File(files, "mods").list().length);
    }
}
