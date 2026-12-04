# Keep JNI callbacks invoked from native C++ engine
-keepclassmembers class com.superpistas.game.MainActivity {
    public void triggerHaptic(int, int);
    public float getDisplayRefreshRate();
    public int getDisplayRotation();
    public java.lang.String getSaveDir();
    public void shareTrackCode(java.lang.String);
    public java.lang.String readClipboardText();
}
