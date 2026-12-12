pluginManagement {
    repositories {
        google()
        mavenCentral()
    }
    // Das Kotlin-Plugin kommt direkt aus Maven Central, ohne Gradle-Plugin-Portal.
    resolutionStrategy {
        eachPlugin {
            if (requested.id.id == "org.jetbrains.kotlin.android") {
                useModule("org.jetbrains.kotlin:kotlin-gradle-plugin:${requested.version}")
            }
        }
    }
}

dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories {
        google()
        mavenCentral()
    }
}

rootProject.name = "strawberrytag-android"
include(":app")
