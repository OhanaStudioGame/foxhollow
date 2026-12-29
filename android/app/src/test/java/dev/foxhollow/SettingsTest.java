package dev.foxhollow;

import java.util.Arrays;
import java.util.Map;
import org.junit.Test;
import static org.junit.Assert.*;

public final class SettingsTest {
    @Test public void gameSettingsAreFiltered() {
        Map<String, Integer> values = Settings.parse(Arrays.asList("fps=1", "volume=40", "aspect=9", "cameraSpeed=-1",
            "scale=3", "broken", "=4", "freeCamera=x", "cameraInvertX=0"));
        assertEquals(3, values.size());
        assertEquals(Integer.valueOf(1), values.get("fps"));
        assertEquals(Integer.valueOf(40), values.get("volume"));
        assertEquals(Integer.valueOf(0), values.get("cameraInvertX"));
    }
}
