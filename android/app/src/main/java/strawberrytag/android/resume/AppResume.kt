package strawberrytag.android.resume

import android.content.Context

/** Ein Lesezeichen-Speicher für die ganze App (Dienst, Oberfläche, später der Sync). */
object AppResume {
    private const val PREFS = "hoerpositionen"
    private const val KEY_DEVICE_ID = "device_id"
    private val validId = Regex("^[0-9a-f]{32}$")

    /** Geräte-ID der Lesezeichen-Uhr; der Sync übernimmt genau diese ID. */
    fun deviceId(context: Context): String {
        val prefs = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
        prefs.getString(KEY_DEVICE_ID, null)?.takeIf { validId.matches(it) }?.let { return it }
        return ResumeStore.newDeviceId().also { prefs.edit().putString(KEY_DEVICE_ID, it).apply() }
    }

    @Volatile private var instance: ResumeStore? = null

    fun store(context: Context): ResumeStore = instance ?: synchronized(this) {
        instance ?: run {
            val app = context.applicationContext
            val file = ResumeFile(app)
            ResumeStore(persist = file::write, deviceId = deviceId(app)).also {
                it.load(file.read())
                instance = it
            }
        }
    }
}
