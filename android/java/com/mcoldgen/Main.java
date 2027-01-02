package com.mcoldgen;

import android.app.Activity;
import android.content.Context;
import android.graphics.Color;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioTrack;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewTreeObserver;
import android.view.Window;
import android.view.WindowManager;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;
import android.widget.FrameLayout;
import android.widget.TextView;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.FileReader;
import java.io.IOException;
import java.io.InputStream;
import java.util.Enumeration;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;
import javax.microedition.khronos.egl.EGL10;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.egl.EGLContext;
import javax.microedition.khronos.egl.EGLDisplay;
import javax.microedition.khronos.egl.EGLSurface;

public final class Main extends Activity implements SurfaceHolder.Callback, Runnable {
    static native void nMain(String dir, String user, String apk, float dpi, int memMb);
    static native void nSize(int w, int h);
    static native void nVisible(int h);
    static native void nContextLost();
    static native void nTouch(int id, int action, float x, float y);
    static native void nPad(int bit, boolean down);
    static native void nAxes(float lx, float ly, float rx, float ry, float lt, float rt, float hx, float hy);
    static native void nLook(float dx, float dy);
    static native void nXperiaPlay();
    static native void nText(byte[] utf8);
    static native void nTypeKey(int sym);
    static native void nAudio(short[] out);
    static native boolean nBackground();
    static native void nForeground();

    static final int KEY_ENTER = 1, KEY_BACKSPACE = 10;

    static boolean loaded;

    String load() {
        if (loaded) return null;
        try { System.loadLibrary("mcoldgen"); loaded = true; return null; }
        catch (UnsatisfiedLinkError e) { android.util.Log.w("mcoldgen", "not unpacked: " + e); }
        try {
            ZipFile z = new ZipFile(getApplicationInfo().sourceDir);
            try {
                ZipEntry e = z.getEntry("lib/" + Build.CPU_ABI + "/libmcoldgen.so");
                if (e == null) e = z.getEntry("lib/armeabi/libmcoldgen.so");
                File so = new File(getFilesDir(), "mcoldgen-" + Long.toHexString(e.getCrc()) + ".so");
                if (so.length() != e.getSize()) {
                    File[] had = getFilesDir().listFiles();
                    for (int i = 0; had != null && i < had.length; i++) if (had[i].getName().startsWith("mcoldgen-")) had[i].delete();
                    FileOutputStream o = new FileOutputStream(so);
                    try { copy(z.getInputStream(e), o); } finally { o.close(); }
                }
                System.load(so.getPath());
                loaded = true;
                return null;
            } finally { z.close(); }
        } catch (Throwable t) {
            android.util.Log.e("mcoldgen", "load", t);
            return "The game's library does not load: " + t.getMessage() + "\nInstall the APK again. It needs about 10 MB free on the phone.";
        }
    }

    static final boolean OLD = Build.VERSION.SDK_INT < 11;
    static final boolean EMULATOR = Build.FINGERPRINT.contains("generic") || Build.FINGERPRINT.contains("sdk");
    static final boolean XPERIA_PLAY = xperiaPlay();
    static boolean xperiaPlay() {
        for (String t : new String[] { Build.MODEL, Build.DEVICE, Build.PRODUCT }) {
            t = t.toLowerCase();
            if (t.contains("r800") || t.contains("so-01d") || t.contains("xperia") && t.contains("play")) return true;
        }
        return false;
    }
    static Main me;
    static final Object lock = new Object();

    static SurfaceHolder holder;
    static boolean paused = true, holding;
    static Thread game;

    GameView view;
    TextView note;
    boolean typing;
    android.net.wifi.WifiManager.MulticastLock wifi;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        me = this;
        if (Build.VERSION.SDK_INT < 9) setRequestedOrientation(0);
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 28) Api28.wholeScreen(getWindow());
        setVolumeControlStream(AudioManager.STREAM_MUSIC);
        view = new GameView(this);
        note = new TextView(this);
        note.setTextColor(Color.WHITE);
        note.setTextSize(20);
        note.setGravity(Gravity.CENTER);
        FrameLayout all = new FrameLayout(this);
        all.addView(view);
        all.addView(note);
        setContentView(all);
        view.getHolder().addCallback(this);
        view.getHolder().setFormat(OLD ? PixelFormat.RGB_565 : PixelFormat.RGBX_8888);
        if (OLD && !EMULATOR) view.getHolder().setType(SurfaceHolder.SURFACE_TYPE_GPU);
        String bad = load();
        if (bad != null) message(bad);
        view.requestFocus();
        try {
            wifi = ((android.net.wifi.WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE)).createMulticastLock("mcoldgen");
            wifi.setReferenceCounted(false);
        } catch (Exception e) { }
        if (Build.VERSION.SDK_INT >= 16) Api16.watchPads(this);
        view.getViewTreeObserver().addOnGlobalLayoutListener(new ViewTreeObserver.OnGlobalLayoutListener() {
            public void onGlobalLayout() {
                Rect r = new Rect();
                view.getWindowVisibleDisplayFrame(r);
                int[] at = new int[2];
                view.getLocationOnScreen(at);
                if (game != null) nVisible(r.bottom - at[1]);
            }
        });
    }
    @Override protected void onResume() {
        super.onResume();
        try { if (wifi != null) wifi.acquire(); } catch (Exception e) { }
        synchronized (lock) { paused = false; lock.notifyAll(); }
    }
    @Override protected void onPause() {
        super.onPause();
        try { if (wifi != null) wifi.release(); } catch (Exception e) { }
        padFree();
        synchronized (lock) { paused = true; lock.notifyAll(); }
    }
    @Override public void onWindowFocusChanged(boolean has) {
        super.onWindowFocusChanged(has);
        if (has && Build.VERSION.SDK_INT >= 19) Api19.immersive(view);
        if (has && XPERIA_PLAY && (Build.VERSION.SDK_INT == 9 || Build.VERSION.SDK_INT == 10)) Api9.watchTouchpad(view);
    }

    static void padFree() {
        if (fbW == 0) return;
        nPad(-1, false);
        nAxes(0, 0, 0, 0, 0, 0, 0, 0);
    }

    public void surfaceCreated(SurfaceHolder h) {}
    public void surfaceChanged(SurfaceHolder h, int f, int w, int height) {
        if (OLD && EMULATOR && holder == null) {
            android.graphics.Canvas c = h.lockCanvas();
            if (c != null) h.unlockCanvasAndPost(c);
        }
        if (Build.VERSION.SDK_INT >= 29) Api29.ownEdges(view, view.getWidth(), view.getHeight());
        if (Build.VERSION.SDK_INT >= 30) Api30.rate(h);
        if (w < height || !loaded) return;
        synchronized (lock) {
            holder = h;
            width = w; this.height = height;
            if (game == null) {
                game = new Thread(null, this, "game", 8 << 20);
                game.start();
            }
            lock.notifyAll();
        }
    }
    int width, height;
    public void surfaceDestroyed(SurfaceHolder h) {
        synchronized (lock) {
            holder = null;
            lock.notifyAll();

            long until = System.currentTimeMillis() + 3000;
            while (holding && System.currentTimeMillis() < until)
                try { lock.wait(100); } catch (InterruptedException e) { return; }
        }
    }

    public void run() {
        try {
            File dir = appFolder(), user = userFolder(dir);
            if (!user.equals(dir)) delete(new File(dir, "data"));
            android.util.DisplayMetrics m = getResources().getDisplayMetrics();
            float dpi = m.densityDpi;
            if (m.xdpi > dpi * 0.6f && m.xdpi < dpi * 1.7f) dpi = m.xdpi;
            if (!eglStart()) throw new IOException("OpenGL does not start");
            new Thread("sound") { @Override public void run() { sound(); } }.start();
            message(null);
            if (XPERIA_PLAY) nXperiaPlay();
            nMain(dir.getAbsolutePath(), user.getAbsolutePath(), getApplicationInfo().sourceDir, dpi, memoryMb());
        } catch (Throwable t) {
            android.util.Log.e("mcoldgen", "start", t);
            message(String.valueOf(t.getMessage() != null ? t.getMessage() : t));
        }
    }

    int memoryMb() {
        try {
            BufferedReader r = new BufferedReader(new FileReader("/proc/meminfo"));
            String l = r.readLine();
            r.close();
            return Integer.parseInt(l.replaceAll("[^0-9]", "")) / 1024;
        } catch (Exception e) { return 0; }
    }

    File appFolder() {
        File dir = null;
        if (Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState())) {
            if (Build.VERSION.SDK_INT >= 8) dir = Api8.files(this);
            else dir = new File(Environment.getExternalStorageDirectory(), "Android/data/" + getPackageName() + "/files");
            if (dir != null) { dir.mkdirs(); if (!dir.isDirectory()) dir = null; }
        }
        return dir != null ? dir : getFilesDir();
    }

    File userFolder(File dir) {
        if (!Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState())) return dir;
        if (Build.VERSION.SDK_INT >= 23 && !Api23.askWrite(this)) return dir;
        File user = new File(Environment.getExternalStorageDirectory(), "games/" + getPackageName());
        try {
            for (String d : new String[] { "saves", "texturepacks", "skinpacks", "photos", "data" }) {
                File f = new File(user, d);
                f.mkdirs();
                new FileOutputStream(new File(f, ".nomedia")).close();
            }
            File read = new File(user, "readme.txt");
            if (!read.exists()) {
                FileOutputStream o = new FileOutputStream(read);
                o.write(("Minecraft Old-Gen Edition\r\n\r\nsaves         your worlds, one folder each\r\n"
                    + "texturepacks  texture packs, one folder each, with its pack.txt\r\n"
                    + "skinpacks     skin packs, .pck files\r\n"
                    + "data          Minecraft's own textures, sounds and music, if the game asks for them\r\n\r\n"
                    + "Copy new ones in, then start the game again. Copy this folder to keep it safe.\r\n").getBytes("UTF-8"));
                o.close();
                if (Build.VERSION.SDK_INT >= 8) Api8.scan(this, read);
            }
        } catch (IOException e) { android.util.Log.w("mcoldgen", "no " + user + ": " + e); return dir; }
        for (String d : new String[] { "saves", "texturepacks", "skinpacks", "photos", "data/texturepacks", "data/skinpacks" }) {
            File[] had = new File(dir, d).listFiles();
            for (int i = 0; had != null && i < had.length; i++)
                moveOver(had[i], new File(new File(user, d.replace("data/", "")), had[i].getName()), user);
        }
        moveOver(new File(dir, "options.txt"), new File(user, "options.txt"), user);
        return user;
    }

    void moveOver(File from, File to, File user) {
        if (!from.exists() || to.exists()) return;
        to.getParentFile().mkdirs();
        if (from.renameTo(to)) return;
        File part = new File(user, "moving");
        delete(part);
        try { copyAll(from, part); } catch (IOException e) { android.util.Log.w("mcoldgen", "move: " + e); delete(part); return; }
        if (part.renameTo(to)) delete(from);
    }
    static void copyAll(File from, File to) throws IOException {
        if (!from.isDirectory()) {
            FileOutputStream o = new FileOutputStream(to);
            try { copy(from, o); o.getFD().sync(); } finally { o.close(); }
            return;
        }
        if (!to.mkdirs()) throw new IOException("no folder " + to);
        File[] in = from.listFiles();
        if (in == null) throw new IOException("cannot list " + from);
        for (File f : in) copyAll(f, new File(to, f.getName()));
    }
    static void delete(File f) {
        File[] in = f.listFiles();
        for (int i = 0; in != null && i < in.length; i++) delete(in[i]);
        f.delete();
    }
    @Override public void onRequestPermissionsResult(int code, String[] what, int[] how) {
        synchronized (lock) { answered = true; lock.notifyAll(); }
    }
    static boolean answered;

    void message(final String s) {
        runOnUiThread(new Runnable() { public void run() {
            note.setText(s);
            note.setVisibility(s == null ? View.GONE : View.VISIBLE);
        } });
    }

    static EGL10 egl;
    static EGLDisplay display;
    static EGLConfig config;
    static EGLContext context;
    static EGLSurface surface, hidden;
    static int fbW, fbH;
    static long lastFrame;

    static boolean eglStart() {
        egl = (EGL10) EGLContext.getEGL();
        display = egl.eglGetDisplay(EGL10.EGL_DEFAULT_DISPLAY);
        if (!egl.eglInitialize(display, new int[2])) return false;
        int[][] want = { { 8, 24 }, { 8, 16 }, { 5, 24 }, { 5, 16 }, { 1, 1 } };
        int[] n = new int[1];

        for (es = Build.VERSION.SDK_INT >= 8 ? 2 : 1; es > 0; es--) {
            config = null;
            for (int bits = EGL10.EGL_WINDOW_BIT | EGL10.EGL_PBUFFER_BIT; bits != 0 && config == null; bits = bits == EGL10.EGL_WINDOW_BIT ? 0 : EGL10.EGL_WINDOW_BIT)
                for (int[] w : want) {
                    if (OLD && w[0] == 8) continue;
                    EGLConfig[] c = new EGLConfig[64];
                    int[] a = { EGL10.EGL_SURFACE_TYPE, bits,
                        es == 2 ? 0x3040  : EGL10.EGL_RED_SIZE, es == 2 ? 4 : w[0],
                        EGL10.EGL_RED_SIZE, w[0],
                        EGL10.EGL_GREEN_SIZE, w[0], EGL10.EGL_BLUE_SIZE, w[0], EGL10.EGL_DEPTH_SIZE, w[1], EGL10.EGL_NONE };
                    if (!egl.eglChooseConfig(display, a, c, 64, n) || n[0] < 1) continue;
                    config = c[0];
                    if (OLD)
                        for (int i = 0; i < n[0]; i++) {
                            int[] red = new int[1], alpha = new int[1];
                            egl.eglGetConfigAttrib(display, c[i], EGL10.EGL_RED_SIZE, red);
                            egl.eglGetConfigAttrib(display, c[i], EGL10.EGL_ALPHA_SIZE, alpha);
                            if (red[0] == 5 && alpha[0] == 0) { config = c[i]; break; }
                        }
                    break;
                }
            if (config == null) continue;
            makeContext();
            if (context != null && context != EGL10.EGL_NO_CONTEXT) break;
        }
        if (es == 0) return false;
        attach();
        return surface != null;
    }

    static void attach() {
        synchronized (lock) {
            for (;;) {
                while (paused || holder == null)
                    try { lock.wait(); } catch (InterruptedException e) { }
                EGLSurface s = null;
                try { s = egl.eglCreateWindowSurface(display, config, holder, null); } catch (RuntimeException e) { }
                if (s == null || s == EGL10.EGL_NO_SURFACE) {
                    try { lock.wait(100); } catch (InterruptedException e) { }
                    continue;
                }
                if (!egl.eglMakeCurrent(display, s, s, context)) {
                    if (egl.eglGetError() == 0x300E ) newContext();
                    egl.eglDestroySurface(display, s);
                    try { lock.wait(100); } catch (InterruptedException e) { }
                    continue;
                }
                surface = s;
                holding = true;
                if (hidden != null) { egl.eglDestroySurface(display, hidden); hidden = null; }
                size();
                return;
            }
        }
    }
    static void size() {
        int[] v = new int[1];
        egl.eglQuerySurface(display, surface, EGL10.EGL_WIDTH, v);  int w = v[0];
        egl.eglQuerySurface(display, surface, EGL10.EGL_HEIGHT, v);
        if (w > 0 && v[0] > 0 && (w != fbW || v[0] != fbH)) { fbW = w; fbH = v[0]; nSize(fbW, fbH); }
    }
    static int es;
    static void makeContext() {
        context = egl.eglCreateContext(display, config, EGL10.EGL_NO_CONTEXT,
            es == 2 ? new int[] { 0x3098 , 2, EGL10.EGL_NONE } : new int[] { EGL10.EGL_NONE });
    }
    static void newContext() {
        egl.eglDestroyContext(display, context);
        makeContext();
        nContextLost();
    }

    static void swap(boolean half) {
        if (surface != null) {
            if (!egl.eglSwapBuffers(display, surface) && egl.eglGetError() == 0x300E) {
                egl.eglMakeCurrent(display, EGL10.EGL_NO_SURFACE, EGL10.EGL_NO_SURFACE, EGL10.EGL_NO_CONTEXT);
                egl.eglDestroySurface(display, surface);
                surface = null;
                newContext();
                attach();
            }
            size();

            long step = half ? 33000000L : 16000000L, now = System.nanoTime();
            if (now - lastFrame < step) {
                long ms = (step - (now - lastFrame)) / 1000000L;
                if (ms > 0) try { Thread.sleep(ms); } catch (InterruptedException e) { }
                now = System.nanoTime();
            }
            lastFrame = now;
        }
        boolean back;
        synchronized (lock) { back = paused || holder == null; }
        if (!back && surface != null) return;

        if (surface != null) {
            hidden = egl.eglCreatePbufferSurface(display, config, new int[] { EGL10.EGL_WIDTH, fbW, EGL10.EGL_HEIGHT, fbH, EGL10.EGL_NONE });
            if (hidden == EGL10.EGL_NO_SURFACE || (hidden != null && !egl.eglMakeCurrent(display, hidden, hidden, context))) hidden = null;
            if (hidden == null) egl.eglMakeCurrent(display, EGL10.EGL_NO_SURFACE, EGL10.EGL_NO_SURFACE, EGL10.EGL_NO_CONTEXT);
            egl.eglDestroySurface(display, surface);
            surface = null;
            synchronized (lock) { holding = false; lock.notifyAll(); }
        }
        if (nBackground() && hidden != null) {
            try { Thread.sleep(5); } catch (InterruptedException e) { }
            return;
        }
        attach();
        nForeground();
        nTouch(0, 3, 0, 0);
    }

    static void exitGame() {
        me.runOnUiThread(new Runnable() { public void run() { me.finish(); System.exit(0); } });
    }

    void sound() {
        android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_AUDIO);
        int min = AudioTrack.getMinBufferSize(44100, AudioFormat.CHANNEL_CONFIGURATION_STEREO, AudioFormat.ENCODING_PCM_16BIT);
        AudioTrack t = new AudioTrack(AudioManager.STREAM_MUSIC, 44100, AudioFormat.CHANNEL_CONFIGURATION_STEREO,
                AudioFormat.ENCODING_PCM_16BIT, Math.max(min, 8192), AudioTrack.MODE_STREAM);
        if (t.getState() != AudioTrack.STATE_INITIALIZED) return;
        short[] buf = new short[2048];
        t.play();
        for (;;) {
            boolean stop;
            synchronized (lock) { stop = paused; }
            if (stop) {
                t.pause();
                synchronized (lock) { while (paused) try { lock.wait(); } catch (InterruptedException e) { } }
                t.play();
            }
            nAudio(buf);
            t.write(buf, 0, buf.length);
        }
    }

    static int padBit(int code) {
        switch (code) {
            case KeyEvent.KEYCODE_BACK: return 0x40000000;
            case KeyEvent.KEYCODE_DPAD_UP: return 0x10;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return 0x20;
            case KeyEvent.KEYCODE_DPAD_DOWN: return 0x40;
            case KeyEvent.KEYCODE_DPAD_LEFT: return 0x80;
            case KeyEvent.KEYCODE_DPAD_CENTER: case 96: return 0x4000;
            case 97: return 0x2000;
            case 99: return 0x8000;
            case 100: return 0x1000;
            case 102: return 0x400;
            case 103: return 0x800;
            case 104: return 0x100;
            case 105: return 0x200;
            case 106: return 0x2;
            case 107: return 0x4;
            case 108: case KeyEvent.KEYCODE_MENU: return 0x8;
            case 109: return 0x1;
        }
        return 0;
    }
    @Override public boolean onKeyDown(int code, KeyEvent e) { return key(code, e, true) || super.onKeyDown(code, e); }
    @Override public boolean onKeyUp(int code, KeyEvent e) { return key(code, e, false) || super.onKeyUp(code, e); }
    boolean key(int code, KeyEvent e, boolean down) {
        if (code == KeyEvent.KEYCODE_BACK && XPERIA_PLAY && e.isAltPressed()) code = 97;
        if (game == null || fbW == 0) return code != KeyEvent.KEYCODE_BACK && padBit(code) != 0;
        if (typing) {
            if (!down) return padBit(code) != 0;
            if (code == 96 || code == 97 || code == 108) { nTypeKey(KEY_DONE); return true; }
            if (code == KeyEvent.KEYCODE_BACK) { nTypeKey(KEY_DONE); return true; }
            if (code == KeyEvent.KEYCODE_DEL) { nTypeKey(KEY_BACKSPACE); return true; }
            if (code == KeyEvent.KEYCODE_ENTER) { nTypeKey(KEY_ENTER); return true; }
            if (code >= KeyEvent.KEYCODE_DPAD_UP && code <= KeyEvent.KEYCODE_DPAD_RIGHT) { nTypeKey(4 + code - KeyEvent.KEYCODE_DPAD_UP); return true; }
            int c = e.getUnicodeChar();
            if (c >= 32) { text(String.valueOf((char) c)); return true; }
            return false;
        }
        int bit = padBit(code);
        if (bit == 0) return false;
        if (e.getRepeatCount() == 0) nPad(bit, down);
        return true;
    }
    @Override public boolean onGenericMotionEvent(MotionEvent e) {
        if (Api9.touchpad(e)) return true;
        return (game != null && fbW > 0 && Api12.pad(e)) || super.onGenericMotionEvent(e);
    }
    static void text(String s) {
        try { nText(s.getBytes("UTF-8")); } catch (java.io.UnsupportedEncodingException e) { }
    }

    @SuppressWarnings("deprecation")
    static void paste() {
        me.runOnUiThread(new Runnable() { public void run() {
            try {
                CharSequence t = ((android.text.ClipboardManager) me.getSystemService(Context.CLIPBOARD_SERVICE)).getText();
                if (me.typing && t != null && t.length() > 0) text(t.length() > 255 ? t.toString().substring(0, 255) : t.toString());
            } catch (Exception e) { }
        } });
    }

    static void keyboard(final boolean on) {
        me.runOnUiThread(new Runnable() { public void run() {
            me.typing = on;
            InputMethodManager m = (InputMethodManager) me.getSystemService(Context.INPUT_METHOD_SERVICE);
            if (on) {
                me.view.requestFocus();
                m.restartInput(me.view);
                m.showSoftInput(me.view, InputMethodManager.SHOW_FORCED);
            } else {
                m.hideSoftInputFromWindow(me.view.getWindowToken(), 0);
                if (Build.VERSION.SDK_INT >= 19) Api19.immersive(me.view);
            }
        } });
    }

    static final class GameView extends SurfaceView {
        GameView(Context c) {
            super(c);
            setFocusable(true);
            setFocusableInTouchMode(true);
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            if (fbW == 0 || getWidth() == 0) return true;
            float kx = (float) fbW / getWidth(), ky = (float) fbH / getHeight();
            int a = e.getAction() & 0xFF, i = (e.getAction() >> 8) & 0xFF;
            switch (a) {
                case MotionEvent.ACTION_DOWN: nTouch(0, 3, 0, 0); i = 0;
                case MotionEvent.ACTION_POINTER_DOWN: nTouch(e.getPointerId(i), 0, e.getX(i) * kx, e.getY(i) * ky); break;
                case MotionEvent.ACTION_UP: i = 0;
                case MotionEvent.ACTION_POINTER_UP: nTouch(e.getPointerId(i), 2, e.getX(i) * kx, e.getY(i) * ky); break;
                case MotionEvent.ACTION_CANCEL: nTouch(0, 3, 0, 0); break;
                case MotionEvent.ACTION_MOVE:
                    for (int p = 0; p < e.getPointerCount(); p++) nTouch(e.getPointerId(p), 1, e.getX(p) * kx, e.getY(p) * ky);
            }
            return true;
        }
        @Override public boolean onKeyPreIme(int code, KeyEvent e) {
            if (me.typing && code == KeyEvent.KEYCODE_BACK) {
                if (e.getAction() == KeyEvent.ACTION_DOWN) nTypeKey(KEY_DONE);
                return true;
            }
            return super.onKeyPreIme(code, e);
        }
        @Override public boolean onCheckIsTextEditor() { return me.typing; }
        @Override public InputConnection onCreateInputConnection(EditorInfo o) {

            o.inputType = EditorInfo.TYPE_CLASS_TEXT | EditorInfo.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD | 0x80000 ;
            o.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI | 0x2000000  | EditorInfo.IME_ACTION_NONE;
            return new BaseInputConnection(this, false) {
                String composing = "";
                @Override public boolean commitText(CharSequence t, int at) { replace(t.toString()); composing = ""; return true; }
                @Override public boolean setComposingText(CharSequence t, int at) { replace(t.toString()); composing = t.toString(); return true; }
                @Override public boolean finishComposingText() { composing = ""; return true; }
                @Override public boolean deleteSurroundingText(int before, int after) {
                    for (int i = 0; i < before; i++) nTypeKey(KEY_BACKSPACE);
                    composing = "";
                    return true;
                }
                @Override public boolean performEditorAction(int action) { nTypeKey(KEY_ENTER); return true; }
                void replace(String t) {
                    int same = 0;
                    while (same < t.length() && same < composing.length() && t.charAt(same) == composing.charAt(same)) same++;
                    for (int i = same; i < composing.length(); i++) nTypeKey(KEY_BACKSPACE);
                    String[] lines = t.substring(same).split("\n", -1);
                    for (int i = 0; i < lines.length; i++) {
                        if (i > 0) nTypeKey(KEY_ENTER);
                        if (lines[i].length() > 0) text(lines[i]);
                    }
                }
            };
        }
    }
    @SuppressWarnings("deprecation")
    static void vibrate(int ms) {
        try { ((android.os.Vibrator)me.getSystemService(Context.VIBRATOR_SERVICE)).vibrate(ms); } catch (Exception e) {}
    }

    static void photo(final String path) {
        new Thread() { public void run() {
            try {
                File from = new File(path);
                String name = "Minecraft_" + System.currentTimeMillis() + ".png", folder = "Minecraft Old-Gen";
                if (Build.VERSION.SDK_INT >= 29) { Api29.photo(me, from, name, folder); return; }
                if (Build.VERSION.SDK_INT >= 23 && !Api23.mayWrite(me)) return;
                File dir = new File(new File(Environment.getExternalStorageDirectory(), "Pictures"), folder);
                dir.mkdirs();
                File to = new File(dir, name);
                FileOutputStream out = new FileOutputStream(to);
                try { copy(from, out); } finally { out.close(); }
                if (Build.VERSION.SDK_INT >= 8) Api8.scan(me, to);
            } catch (Exception e) { android.util.Log.w("mcoldgen", "photo: " + e); }
        } }.start();
    }
    static void copy(InputStream in, java.io.OutputStream out) throws IOException {
        byte[] b = new byte[65536];
        for (int n; (n = in.read(b)) > 0;) out.write(b, 0, n);
    }
    static void copy(File from, java.io.OutputStream out) throws IOException {
        InputStream in = new java.io.FileInputStream(from);
        try {
            copy(in, out);
        } finally { in.close(); }
    }
    static final int KEY_DONE = 100;

    static final class Api8 {
        static File files(Context c) { return c.getExternalFilesDir(null); }
        static void scan(Context c, File f) { android.media.MediaScannerConnection.scanFile(c, new String[] { f.getPath() }, null, null); }
    }
    static final class Api23 {

        static boolean askWrite(final Main a) {
            if (a.checkSelfPermission("android.permission.WRITE_EXTERNAL_STORAGE") == 0) return true;
            synchronized (lock) { answered = false; }
            a.runOnUiThread(new Runnable() { public void run() {
                a.requestPermissions(new String[] { "android.permission.WRITE_EXTERNAL_STORAGE", "android.permission.READ_EXTERNAL_STORAGE" }, 2);
            } });
            synchronized (lock) { while (!answered) try { lock.wait(); } catch (InterruptedException e) { break; } }
            return a.checkSelfPermission("android.permission.WRITE_EXTERNAL_STORAGE") == 0;
        }
        static boolean mayWrite(final Activity a) {
            final String p = "android.permission.WRITE_EXTERNAL_STORAGE";
            if (a.checkSelfPermission(p) == 0) return true;
            a.runOnUiThread(new Runnable() { public void run() { a.requestPermissions(new String[] { p }, 1); } });
            return false;
        }
    }

    static final class Api9 {
        static boolean touchpad(MotionEvent e) {
            if (e.getSource() != 0x100008) return false;
            if (game == null || fbW == 0) return true;
            int a = e.getAction() & 0xFF, gone = a == MotionEvent.ACTION_POINTER_UP ? (e.getAction() >> 8) & 0xFF : -1;
            boolean none = a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL;
            float lx = 0, ly = 0;
            int look = -1;
            for (int i = 0; i < e.getPointerCount() && !none; i++) {
                if (i == gone) continue;
                float x = e.getX(i), y = e.getY(i);
                if (x < 483) {
                    lx = (x - 180) / 140; ly = (y - 180) / 140;
                    float d = (float) Math.sqrt(lx * lx + ly * ly);
                    if (d < 0.2f) lx = ly = 0;
                    else if (d > 1) { lx /= d; ly /= d; }
                } else {
                    look = e.getPointerId(i);
                    if (look == lookId) nLook((x - lookX) * 2.2f, (y - lookY) * 2.2f);
                    lookX = x; lookY = y;
                }
            }
            lookId = look;
            nAxes(lx, ly, 0, 0, 0, 0, 0, 0);
            return true;
        }
        static int lookId = -1;
        static float lookX, lookY;

        static boolean watched;
        static void watchTouchpad(View v) {
            if (watched) return;
            watched = true;
            try {
                Object root = v.getRootView().getParent();
                java.lang.reflect.Field ch = root.getClass().getDeclaredField("mInputChannel"), ih = root.getClass().getDeclaredField("mInputHandler");
                ch.setAccessible(true); ih.setAccessible(true);
                Object channel = ch.get(root);
                final Object own = ih.get(root);
                Class<?> queue = Class.forName("android.view.InputQueue"), handler = Class.forName("android.view.InputHandler");
                java.lang.reflect.Method off = queue.getMethod("unregisterInputChannel", channel.getClass());
                java.lang.reflect.Method on = queue.getMethod("registerInputChannel", channel.getClass(), handler, android.os.MessageQueue.class);
                Object front = java.lang.reflect.Proxy.newProxyInstance(Main.class.getClassLoader(), new Class<?>[] { handler },
                    new java.lang.reflect.InvocationHandler() {
                        public Object invoke(Object p, java.lang.reflect.Method m, Object[] a) throws Throwable {
                            if (m.getName().equals("handleMotion") && touchpad((MotionEvent) a[0])) { ((Runnable) a[1]).run(); return null; }
                            return m.invoke(own, a);
                        }
                    });
                off.invoke(null, channel);
                try { on.invoke(null, channel, front, android.os.Looper.myQueue()); }
                catch (Exception e) { on.invoke(null, channel, own, android.os.Looper.myQueue()); throw e; }
                android.util.Log.i("mcoldgen", "touchpad watched");
            } catch (Exception e) { android.util.Log.w("mcoldgen", "no touchpad", e); }
        }
    }
    static final class Api12 {
        static boolean pad(MotionEvent e) {
            if ((e.getSource() & 0x1000010) != 0x1000010 || e.getAction() != MotionEvent.ACTION_MOVE) return false;
            float lt = Math.max(e.getAxisValue(17), e.getAxisValue(23)), rt = Math.max(e.getAxisValue(18), e.getAxisValue(22));

            boolean z = e.getDevice() == null || e.getDevice().getMotionRange(11) != null;
            nAxes(flat(e, 0), flat(e, 1), flat(e, z ? 11 : 12), flat(e, z ? 14 : 13), lt, rt, e.getAxisValue(15), e.getAxisValue(16));
            return true;
        }
        static float flat(MotionEvent e, int axis) { float v = e.getAxisValue(axis); return Math.abs(v) < 0.15f ? 0 : v; }
    }
    static final class Api16 {
        static void watchPads(Context c) {
            ((android.hardware.input.InputManager) c.getSystemService(Context.INPUT_SERVICE)).registerInputDeviceListener(
                new android.hardware.input.InputManager.InputDeviceListener() {
                    public void onInputDeviceAdded(int id) {}
                    public void onInputDeviceChanged(int id) {}
                    public void onInputDeviceRemoved(int id) { padFree(); }
                }, null);
        }
    }
    static final class Api19 {
        static void immersive(View v) { v.setSystemUiVisibility(0x1706); }
    }
    static final class Api29 {
        static void photo(Context c, File from, String name, String folder) throws IOException {
            android.content.ContentValues v = new android.content.ContentValues();
            v.put("_display_name", name);
            v.put("mime_type", "image/png");
            v.put("relative_path", "Pictures/" + folder);
            android.net.Uri u = c.getContentResolver().insert(android.provider.MediaStore.Images.Media.EXTERNAL_CONTENT_URI, v);
            java.io.OutputStream out = c.getContentResolver().openOutputStream(u);
            try { copy(from, out); } finally { out.close(); }
        }
        static void ownEdges(View v, int w, int h) {
            v.setSystemGestureExclusionRects(java.util.Collections.singletonList(new Rect(0, 0, w, h)));
        }
    }
    static final class Api30 {
        static void rate(SurfaceHolder h) { h.getSurface().setFrameRate(60, 0); }
    }
    static final class Api28 {
        static void wholeScreen(Window w) {
            WindowManager.LayoutParams p = w.getAttributes();
            p.layoutInDisplayCutoutMode = 1;
            w.setAttributes(p);
        }
    }
}
