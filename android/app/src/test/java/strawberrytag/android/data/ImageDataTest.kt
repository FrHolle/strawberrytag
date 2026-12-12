package strawberrytag.android.data

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertNull
import org.junit.Test
import java.io.ByteArrayInputStream

class ImageDataTest {
    @Test
    fun readLimitedKeepsSmallData() {
        val data = ByteArray(200_000) { it.toByte() }
        assertArrayEquals(data, ImageData.readLimited(ByteArrayInputStream(data), 200_000))
    }

    @Test
    fun readLimitedRejectsOversizedData() {
        assertNull(ImageData.readLimited(ByteArrayInputStream(ByteArray(200_001)), 200_000))
    }
}
