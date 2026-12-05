# Balloon Cat (VST3) by Ushear

A distortion with a balloon cat that gets angrier as you turn it up.

## Option A: let GitHub build it (no compiler needed)
1. Make a free GitHub repo, upload this whole folder (keep the `.github` folder!).
2. Go to the **Actions** tab. The "Build Balloon Cat" workflow runs automatically (a few minutes).
3. Open the finished run, download the artifact for your OS, unzip it.
4. Windows: copy `Balloon Cat.vst3` to `C:\Program Files\Common Files\VST3\`
5. FL Studio: Options > Manage plugins > **Find plugins**. Look for "Balloon Cat" (add to a mixer slot).

## Option B: build locally
Needs CMake 3.22+ and Visual Studio 2022 (Desktop C++) or Xcode.

    cmake -B build
    cmake --build build --config Release --target BalloonCat_VST3

Output: `build/BalloonCat_artefacts/Release/VST3/Balloon Cat.vst3`
You can also build the `BalloonCat_Standalone` target to test it as a normal app.

## Mac note
Unsigned plugins may be blocked by Gatekeeper. Run: `xattr -cr "Balloon Cat.vst3"`
