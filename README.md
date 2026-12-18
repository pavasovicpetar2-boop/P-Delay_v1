# P-Delay

Stereo / mono delay (VST3) with Musical or Time base, Color (saturation + width) and a 24 dB/oct EQ.
Light theme (default) and dark theme, switched with the half-filled circle in the top-right corner.

Musical lengths, longest to shortest (D = dotted, T = triplet):
1/1D, 1/1, 1/2D, 1/2, 1/4D, 1/4, 1/8D, 1/8, 1/16D, 1/8T, 1/16, 1/32D, 1/16T, 1/32, 1/64D, 1/64

## Build on a Mac without installing anything (GitHub)
1. Create a free GitHub account and a new empty repository.
2. Upload ALL files in this folder (keep the folder structure, including the hidden `.github` folder).
   Tip: the hidden folder is easiest to upload by dragging the whole unzipped folder contents into GitHub's upload page.
3. Open the repo's **Actions** tab and wait for "Build VST3 (macOS)" to finish (about 10 minutes).
4. Open the finished run, download the `P-Delay-mac` artifact (a zip) and unzip it until you see `P-Delay-vst3-mac.zip`, then unzip that too.
5. Move `P-Delay.vst3` to `~/Library/Audio/Plug-Ins/VST3/`
   (Finder: Go > Go to Folder... and paste that path. Create the folders if they don't exist.)
6. Because the plugin is not signed by Apple, macOS blocks it after download. Open Terminal and run:

       xattr -cr ~/Library/Audio/Plug-Ins/VST3/P-Delay.vst3

7. In Reaper: Preferences > Plug-ins > VST > Re-scan (or Clear cache and re-scan).

The build is universal, so it works on both Apple Silicon and Intel Macs.

## Font
The UI uses Futura, which comes with macOS.

## Build locally
Install Xcode and CMake, then:

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Output: `build/PDelay_artefacts/Release/VST3/`
