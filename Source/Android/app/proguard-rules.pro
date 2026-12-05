# Being able to get sensible stack traces from users is more important
# than the space savings obfuscation could give us
-dontobfuscate

# Required for R8 full mode
-dontwarn org.bouncycastle.jsse.BCSSLParameters
-dontwarn org.bouncycastle.jsse.BCSSLSocket
-dontwarn org.bouncycastle.jsse.provider.BouncyCastleJsseProvider
-dontwarn org.conscrypt.Conscrypt$Version
-dontwarn org.conscrypt.Conscrypt
-dontwarn org.conscrypt.ConscryptHostnameVerifier
-dontwarn org.openjsse.javax.net.ssl.SSLParameters
-dontwarn org.openjsse.javax.net.ssl.SSLSocket
-dontwarn org.openjsse.net.ssl.OpenJSSE

# This is referenced in JNI_OnLoad.
-keep class androidx.core.util.Pair {
    <init>(java.lang.Object, java.lang.Object);
}

# NativeLibrary.Initialize looks these up with JNI. Nothing in Java calls the
# static methods, so R8 removes them from release builds and the process aborts
# on startup.
-keep class org.dolphinemu.dolphinemu.features.input.model.ControllerInterface {
    <methods>;
}

-keep class org.dolphinemu.dolphinemu.features.input.model.DolphinSensorEventListener {
    <init>(...);
    <methods>;
}

-keep class org.dolphinemu.dolphinemu.features.input.model.DolphinVibratorManager {
    <methods>;
}

-keep class org.dolphinemu.dolphinemu.features.netplay.model.NetplayBrowser {
    <methods>;
}

-keep class org.dolphinemu.dolphinemu.features.netplay.model.NetplayBrowserSession {
    <init>(...);
}

-keep class org.dolphinemu.dolphinemu.features.netplay.model.BrowserListResult {
    <init>(...);
}

-keep class org.dolphinemu.dolphinemu.features.netplay.model.Player {
    <init>(...);
}
