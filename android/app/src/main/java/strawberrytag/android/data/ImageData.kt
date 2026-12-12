package strawberrytag.android.data

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import java.io.ByteArrayOutputStream
import java.io.InputStream

/** Begrenztes Einlesen und vorsichtiges Dekodieren von Bilddaten aus fremden Quellen (Dateien, Netz). */
object ImageData {
    /** Größte Coverdatei, die eingebettet wird. */
    const val MAX_BYTES = 10 * 1024 * 1024

    /** Größte Kantenlänge, die das Bild haben darf (schützt vor riesigen Pixelmaßen in kleinen Dateien). */
    private const val MAX_EDGE = 8192

    /** Liest höchstens [max] Bytes; ist der Strom länger, null. */
    fun readLimited(input: InputStream, max: Int = MAX_BYTES): ByteArray? {
        val out = ByteArrayOutputStream()
        val buf = ByteArray(64 * 1024)
        var total = 0
        while (true) {
            val n = input.read(buf)
            if (n < 0) return out.toByteArray()
            total += n
            if (total > max) return null
            out.write(buf, 0, n)
        }
    }

    /** Pixelmaße, wenn die Daten ein lesbares Bild mit vernünftiger Größe sind, sonst null. */
    fun bounds(data: ByteArray): Pair<Int, Int>? {
        val o = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeByteArray(data, 0, data.size, o)
        val w = o.outWidth
        val h = o.outHeight
        return if (w in 1..MAX_EDGE && h in 1..MAX_EDGE) w to h else null
    }

    /** MIME-Typ des Bildes laut Inhalt (nicht laut Absender), oder null. */
    fun mimeType(data: ByteArray): String? {
        val o = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeByteArray(data, 0, data.size, o)
        return o.outMimeType?.takeIf { it == "image/jpeg" || it == "image/png" }
    }

    /** Dekodiert verkleinert auf etwa [maxPx] Kantenlänge. */
    fun decode(data: ByteArray, maxPx: Int): Bitmap? {
        val (w, h) = bounds(data) ?: return null
        var sample = 1
        while (maxOf(w, h) / (sample * 2) >= maxPx) sample *= 2
        val o = BitmapFactory.Options().apply { inSampleSize = sample }
        return runCatching { BitmapFactory.decodeByteArray(data, 0, data.size, o) }.getOrNull()
    }
}
