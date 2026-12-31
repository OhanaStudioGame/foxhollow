package dev.foxhollow;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.nio.channels.FileChannel;
import java.nio.file.Files;
import java.util.Arrays;
import java.util.Random;
import java.util.concurrent.CancellationException;
import java.util.zip.CRC32;
import java.util.zip.Deflater;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;
import org.junit.Rule;
import org.junit.Test;
import org.junit.rules.TemporaryFolder;
import static org.junit.Assert.*;

public final class TexturePackTest {
    @Rule public TemporaryFolder folder = new TemporaryFolder();

    private static byte[] bytes(int method, String... names) throws IOException {
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        try (ZipOutputStream zip = new ZipOutputStream(output)) {
            for (String name : names) {
                byte[] data = name.getBytes("UTF-8");
                ZipEntry entry = new ZipEntry(name);
                entry.setMethod(method);
                if (method == ZipEntry.STORED) {
                    CRC32 crc = new CRC32();
                    crc.update(data);
                    entry.setSize(data.length);
                    entry.setCrc(crc.getValue());
                }
                zip.putNextEntry(entry);
                zip.write(data);
                zip.closeEntry();
            }
        }
        return output.toByteArray();
    }

    private FileChannel open(byte[] data) throws IOException {
        File file = folder.newFile();
        Files.write(file.toPath(), data);
        return FileChannel.open(file.toPath());
    }

    private FileChannel zip(String... names) throws IOException { return open(bytes(ZipEntry.DEFLATED, names)); }

    private static int install(FileChannel source, File files) throws IOException {
        return TexturePack.install(source, files, (done, bytes) -> {}, () -> false);
    }

    @Test public void readsEntriesThatStreamsRefuse() throws IOException {
        File files = folder.newFolder();
        byte[] data = bytes(ZipEntry.STORED, "GSA/Cape Claw/tex1_8x8_00_6.dds", "GSA/tex1_8x8_01_6_arb.dds");
        for (int i = 0; i + 4 < data.length; ++i) {
            if (data[i] != 'P' || data[i + 1] != 'K') continue;
            if (data[i + 2] == 3 && data[i + 3] == 4) data[i + 6] |= 8;
            if (data[i + 2] == 1 && data[i + 3] == 2) data[i + 8] |= 8;
        }
        assertThrows(IOException.class, () -> {
            try (ZipInputStream stream = new ZipInputStream(new ByteArrayInputStream(data))) { stream.getNextEntry(); }
        });
        assertEquals(2, install(open(data), files));
        assertEquals("GSA/Cape Claw/tex1_8x8_00_6.dds",
            new String(Files.readAllBytes(new File(files, "mods/ohana-textures/textures/tex1_8x8_00_6.dds").toPath())));
    }

    @Test public void readsArchiveAfterOtherData() throws IOException {
        byte[] data = bytes(ZipEntry.DEFLATED, "tex1_8x8_00_6.dds"), moved = new byte[data.length + 100];
        System.arraycopy(data, 0, moved, 100, data.length);
        assertEquals(1, install(open(moved), folder.newFolder()));
    }

    @Test public void explainsRefusedFiles() throws IOException {
        File files = folder.newFolder();
        assertThrows(Archive.NotZipException.class, () -> install(open("Rar! not a zip archive at all, really".getBytes()), files));
        byte[] data = bytes(ZipEntry.DEFLATED, "tex1_8x8_00_6.dds");
        assertThrows(Archive.DamagedException.class, () -> install(open(Arrays.copyOf(data, data.length / 2)), files));
        byte[] other = data.clone();
        for (int i = 0; i + 12 < other.length; ++i)
            if (other[i] == 'P' && other[i + 1] == 'K' && other[i + 2] == 1 && other[i + 3] == 2) other[i + 10] = 14;
        assertEquals(14, assertThrows(Archive.MethodException.class, () -> install(open(other), files)).method);
    }

    @Test public void inflatesOrdinaryStreams() throws IOException {
        Random random = new Random(5);
        byte[] data = new byte[400000];
        for (int i = 0; i < data.length; ++i)
            data[i] = i > 40000 && random.nextInt(5) > 0 ? data[i - 1 - random.nextInt(3) * 9000] : (byte)random.nextInt(40);
        for (int level : new int[] {0, 1, 6, 9}) {
            Deflater deflater = new Deflater(level, true);
            deflater.setInput(data);
            deflater.finish();
            byte[] packed = new byte[500000];
            int length = deflater.deflate(packed);
            ByteArrayOutputStream output = new ByteArrayOutputStream();
            new Archive.Inflate64(new ByteArrayInputStream(packed, 0, length), output).run();
            assertArrayEquals(data, output.toByteArray());
        }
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
