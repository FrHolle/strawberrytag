package strawberrytag.android.tagging

/** Die bearbeitbaren Felder mit denselben Namen wie in den Formatstrings des Desktop-Strawberrytag. */
object TagFields {
    const val FILENAME = "filename"

    val editable = listOf(
        "title", "artist", "album", "albumartist", "track", "disc", "year", "genre",
        "composer", "performer", "grouping", "comment", "lyrics", FILENAME,
    )

    /** Felder, auf die Aktionen ohne Feldangabe wirken. */
    val text = listOf("title", "artist", "album", "albumartist", "genre", "composer", "performer", "grouping", "comment")

    /** Felder im Editor (Dateiname und Lyrics haben eigene Bereiche). */
    val form = listOf("title", "artist", "album", "albumartist", "track", "disc", "year", "genre", "composer", "performer", "grouping", "comment")

    val numeric = setOf("track", "disc", "year")

    fun label(field: String) = when (field) {
        "title" -> "Titel"
        "artist" -> "Interpret"
        "album" -> "Album"
        "albumartist" -> "Album-Interpret"
        "track" -> "Titel-Nr."
        "disc" -> "CD-Nr."
        "year" -> "Jahr"
        "genre" -> "Genre"
        "composer" -> "Komponist"
        "performer" -> "Ausführender"
        "grouping" -> "Gruppierung"
        "comment" -> "Kommentar"
        "lyrics" -> "Songtext"
        FILENAME -> "Dateiname"
        else -> field
    }

    /** Zusätzliche Platzhalter für Formatstrings, z. B. `%track2%` zweistellig. */
    fun formatValue(field: String, values: Map<String, String>): String? = when (field) {
        "track2" -> values["track"]?.toIntOrNull()?.let { "%02d".format(it) } ?: values["track"]
        "disc2" -> values["disc"]?.toIntOrNull()?.let { "%02d".format(it) } ?: values["disc"]
        else -> values[field]
    }
}

/** Werte für die Platzhalter beim Mehrfachbearbeiten. */
object Multi {
    const val KEEP = "<keep>"
    const val BLANK = "<blank>"
}
