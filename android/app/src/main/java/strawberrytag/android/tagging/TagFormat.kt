package strawberrytag.android.tagging

/**
 * Mp3tag-artige Formatstrings mit Platzhaltern wie `%artist%`.
 * Portiert aus `src/tagtable/tagformatparser.cpp` des Desktop-Strawberrytag, gleiches Verhalten.
 */
object TagFormat {
    const val DUMMY = "dummy"
    private val placeholder = Regex("%([A-Za-z0-9_]+)%")
    private val fieldName = Regex("^[A-Za-z0-9_]+$")

    fun placeholders(pattern: String): List<String> =
        placeholder.findAll(pattern).map { it.groupValues[1].lowercase() }.toList()

    fun isValidPattern(pattern: String, knownFields: Collection<String>): Boolean {
        val fields = placeholders(pattern)
        return fields.isNotEmpty() && fields.all { it == DUMMY || it in knownFields }
    }

    /**
     * Liest Feldwerte aus einem Dateipfad, z. B. `%track% - %artist% - %title%` gegen den Dateinamen ohne Endung.
     * Ein Muster mit `/` greift auf so viele Ordnerebenen zu, wie es hat.
     */
    fun parseFilename(pattern: String, filePath: String): Map<String, String>? {
        val normalized = pattern.replace('\\', '/').trimStart('/')
        if (normalized.isEmpty()) return null

        val path = filePath.replace('\\', '/')
        val fileName = path.substringAfterLast('/')
        val dir = if ('/' in path) path.substringBeforeLast('/') else ""
        var subject = if ('.' in fileName) fileName.substringBeforeLast('.') else fileName
        val levels = normalized.count { it == '/' }
        if (levels > 0) {
            val dirs = dir.split('/').filter { it.isNotEmpty() }
            if (dirs.size < levels) return null
            subject = dirs.takeLast(levels).joinToString("/") + "/" + subject
        }

        val regex = StringBuilder("^")
        val groups = ArrayList<String>()
        var pos = 0
        for (m in placeholder.findAll(normalized)) {
            regex.append(Regex.escape(normalized.substring(pos, m.range.first)).takeIf { m.range.first > pos } ?: "")
            val field = m.groupValues[1].lowercase()
            if (field == DUMMY) regex.append("[^/]*?") else {
                regex.append("(?<g${groups.size}>[^/]*?)")
                groups += field
            }
            pos = m.range.last + 1
        }
        if (pos < normalized.length) regex.append(Regex.escape(normalized.substring(pos)))
        regex.append("$")
        if (groups.isEmpty()) return null

        val match = runCatching { Regex(regex.toString()) }.getOrNull()?.matchEntire(subject) ?: return null
        val values = LinkedHashMap<String, String>()
        groups.forEachIndexed { i, field ->
            val value = match.groups["g$i"]?.value.orEmpty().trim()
            if (values[field].isNullOrEmpty()) values[field] = value
        }
        return values
    }

    /** Ersetzt Platzhalter durch Werte; `%%` ist ein Prozentzeichen, unbekannte Platzhalter bleiben stehen. */
    fun format(format: String, value: (String) -> String?): String {
        val out = StringBuilder(format.length)
        var i = 0
        while (i < format.length) {
            val c = format[i]
            if (c != '%') { out.append(c); i++; continue }
            if (i + 1 < format.length && format[i + 1] == '%') { out.append('%'); i += 2; continue }
            val end = format.indexOf('%', i + 1)
            if (end == -1) { out.append(format, i, format.length); break }
            val field = format.substring(i + 1, end)
            val v = if (fieldName.matches(field)) value(field.lowercase()) else null
            if (v != null) { out.append(v); i = end + 1 } else { out.append(c); i++ }
        }
        return out.toString()
    }

    /** Ersetzt Zeichen, die in Dateinamen auf üblichen Dateisystemen nicht erlaubt sind. */
    fun sanitizeFilename(name: String): String {
        val maxBytes = 240
        val sb = StringBuilder(name.length)
        for (ch in name) {
            val type = Character.getType(ch)
            val format = type == Character.FORMAT.toInt() && ch != '‌' && ch != '‍'
            val bad = ch in "/\\:*?\"<>|" || type == Character.CONTROL.toInt() || format ||
                type == Character.LINE_SEPARATOR.toInt() || type == Character.PARAGRAPH_SEPARATOR.toInt()
            sb.append(if (bad) '_' else ch)
        }
        var result = sb.toString().trim().trimEnd('.', ' ')
        if (result.isEmpty()) return result
        if (Regex("^(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])(\\..*)?$", RegexOption.IGNORE_CASE).matches(result)) result = "_$result"
        while (result.toByteArray(Charsets.UTF_8).size > maxBytes) {
            result = result.dropLast(if (result.length >= 2 && result.last().isLowSurrogate()) 2 else 1)
        }
        return result.trimEnd('.', ' ')
    }
}
