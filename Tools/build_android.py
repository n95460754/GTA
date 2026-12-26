#!/usr/bin/env python3
"""Build the Android APK (Build/package/NextGenOpenWorld-<ver>.apk) without Gradle:

  1. CMake + NDK: libmain.so (the game) and libSDL2.so for arm64-v8a and x86_64
  2. javac + d8: SDL's Java glue + GameActivity -> classes.dex
  3. aapt2: manifest, icons and the game assets (textures, models)
  4. zipalign + apksigner (debug key, or your own via NGOW_KEYSTORE / NGOW_KEYSTORE_PASS)

Environment: ANDROID_SDK (with platforms;android-34, build-tools;35.0.0, ndk;27.x), a JDK,
SDL2 source at Build/deps/sdl2-src/SDL2-<ver> (downloaded automatically if missing).
"""
import glob, os, shutil, subprocess, sys, tarfile, urllib.request, zipfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SDL_VER = "2.30.10"
ABIS = ["arm64-v8a", "x86_64"]
API = "34"
BT = "35.0.0"

def run(cmd, **kw):
    print("+", " ".join(cmd[:6]), "..." if len(cmd) > 6 else "")
    subprocess.run(cmd, check=True, **kw)

def main():
    version = sys.argv[sys.argv.index("--version") + 1] if "--version" in sys.argv else "0.7.0"
    sdk = os.environ.get("ANDROID_SDK") or os.environ.get("ANDROID_HOME")
    if not sdk:
        sys.exit("Set ANDROID_SDK to your Android SDK directory")
    ndk = sorted(glob.glob(os.path.join(sdk, "ndk", "*")))[-1]
    bt = os.path.join(sdk, "build-tools", BT)
    android_jar = os.path.join(sdk, "platforms", f"android-{API}", "android.jar")
    work = os.path.join(ROOT, "Build", "android")
    os.makedirs(work, exist_ok=True)

    sdl_src = os.path.join(ROOT, "Build", "deps", "sdl2-src", f"SDL2-{SDL_VER}")
    if not os.path.isdir(sdl_src):
        os.makedirs(os.path.dirname(sdl_src), exist_ok=True)
        tgz = os.path.join(ROOT, "Build", "deps", "sdl2-src.tar.gz")
        urllib.request.urlretrieve(f"https://github.com/libsdl-org/SDL/releases/download/release-{SDL_VER}/SDL2-{SDL_VER}.tar.gz", tgz)
        with tarfile.open(tgz) as t:
            t.extractall(os.path.dirname(sdl_src))

    # 1. Native libraries
    libs = {}
    for abi in ABIS:
        bdir = os.path.join(work, "cmake-" + abi)
        run(["cmake", "-S", ROOT, "-B", bdir, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
             f"-DCMAKE_TOOLCHAIN_FILE={ndk}/build/cmake/android.toolchain.cmake", f"-DANDROID_ABI={abi}",
             "-DANDROID_PLATFORM=android-24", "-DANDROID_STL=c++_static", f"-DNGOW_SDL2_SOURCE={sdl_src}"],
            stdout=subprocess.DEVNULL)
        run(["cmake", "--build", bdir, "--target", "main", "SDL2"])
        libs[abi] = [os.path.join(bdir, "libmain.so"), glob.glob(os.path.join(bdir, "sdl2", "libSDL2.so"))[0]]

    # 2. Java -> dex
    jsrc = os.path.join(work, "java-src")
    shutil.rmtree(jsrc, ignore_errors=True)
    shutil.copytree(os.path.join(sdl_src, "android-project", "app", "src", "main", "java"), jsrc)
    shutil.copytree(os.path.join(ROOT, "packaging", "android", "java"), jsrc, dirs_exist_ok=True)
    classes = os.path.join(work, "classes"); shutil.rmtree(classes, ignore_errors=True); os.makedirs(classes)
    javas = glob.glob(os.path.join(jsrc, "**", "*.java"), recursive=True)
    run(["javac", "-nowarn", "-source", "8", "-target", "8", "-encoding", "UTF-8", "-cp", android_jar, "-d", classes] + javas,
        stderr=subprocess.DEVNULL)
    dexdir = os.path.join(work, "dex"); shutil.rmtree(dexdir, ignore_errors=True); os.makedirs(dexdir)
    run([os.path.join(bt, "d8"), "--release", "--min-api", "24", "--lib", android_jar, "--output", dexdir]
        + glob.glob(os.path.join(classes, "**", "*.class"), recursive=True))

    # 3. Resources, manifest and assets
    assets = os.path.join(work, "assets"); shutil.rmtree(assets, ignore_errors=True)
    for sub in ("Textures", "Models"):
        shutil.copytree(os.path.join(ROOT, "Assets", sub), os.path.join(assets, "Assets", sub))
    names = sorted(os.path.relpath(p, assets).replace(os.sep, "/") for p in glob.glob(os.path.join(assets, "Assets", "**", "*"), recursive=True) if os.path.isfile(p))
    with open(os.path.join(assets, "asset_list.txt"), "w") as f:
        f.write("\n".join(names) + "\n")
    manifest = os.path.join(work, "AndroidManifest.xml")
    m = open(os.path.join(ROOT, "packaging", "android", "AndroidManifest.xml")).read()
    m = m.replace('android:versionName="0.7.0"', f'android:versionName="{version}"')
    open(manifest, "w").write(m)
    flat = os.path.join(work, "res.zip")
    run([os.path.join(bt, "aapt2"), "compile", "--dir", os.path.join(ROOT, "packaging", "android", "res"), "-o", flat])
    unsigned = os.path.join(work, "unsigned.apk")
    run([os.path.join(bt, "aapt2"), "link", "-o", unsigned, "-I", android_jar, "--manifest", manifest, "-A", assets, flat])
    with zipfile.ZipFile(unsigned, "a", zipfile.ZIP_DEFLATED) as z:
        z.write(os.path.join(dexdir, "classes.dex"), "classes.dex")
        for abi, files in libs.items():
            for so in files:
                z.write(so, f"lib/{abi}/{os.path.basename(so)}")

    # 4. Align and sign
    aligned = os.path.join(work, "aligned.apk")
    run([os.path.join(bt, "zipalign"), "-f", "-p", "4", unsigned, aligned])
    ks = os.environ.get("NGOW_KEYSTORE") or os.path.join(work, "debug.keystore")
    pw = os.environ.get("NGOW_KEYSTORE_PASS", "android")
    if not os.path.exists(ks):
        run(["keytool", "-genkeypair", "-keystore", ks, "-storepass", pw, "-keypass", pw, "-alias", "ngow", "-keyalg", "RSA",
             "-keysize", "2048", "-validity", "10000", "-dname", "CN=Next Gen Open World, O=Next Gen Open World"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    out = os.path.join(ROOT, "Build", "package", f"NextGenOpenWorld-{version}.apk")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    run([os.path.join(bt, "apksigner"), "sign", "--ks", ks, "--ks-pass", "pass:" + pw, "--key-pass", "pass:" + pw,
         "--ks-key-alias", "ngow", "--out", out, aligned])
    print(f"built {out} ({os.path.getsize(out) // 1024} KiB)")

if __name__ == "__main__":
    main()
