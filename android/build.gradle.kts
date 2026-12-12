plugins {
    id("com.android.application") version "9.5.1" apply false
    // Hebt die von AGP mitgebrachte Kotlin-Version an; die App nutzt die in AGP eingebaute Kotlin-Unterstützung.
    id("org.jetbrains.kotlin.android") version "2.2.21" apply false
    id("org.jetbrains.kotlin.plugin.compose") version "2.2.21" apply false
}

// Build-Ausgaben optional außerhalb des Projektordners, z. B. wenn er in einem
// Cloud-Ordner liegt: in local.properties `build.dir=/pfad/außerhalb` setzen.
val localProps = java.util.Properties().apply {
    rootProject.file("local.properties").takeIf { it.exists() }?.inputStream()?.use { load(it) }
}
localProps.getProperty("build.dir")?.let { dir ->
    allprojects { layout.buildDirectory.set(file("$dir/${if (this == rootProject) "root" else name}")) }
}
