<div align="center">
  <img src="assets/meltycat-icon.png" width="96" alt="MeltyCat">
  <h1>MeltyCat</h1>
  <p>MeltyCat is a free, open-source desktop pet for macOS and Windows: a soft little cat that melts onto the top-right corner of your active window.</p>
  <p><a href="https://meltycat.app">meltycat.app</a> · <strong>English</strong> · <a href="README.zh-CN.md">简体中文</a></p>
  <p>
    <a href="../../releases/latest"><img src="https://img.shields.io/badge/Download-latest%20release-d9783a?style=flat-square" alt="Download the latest release"></a>
    <img src="https://img.shields.io/badge/Windows-10%20%7C%2011-7b6fcf?style=flat-square" alt="Windows 10 | 11">
    <img src="https://img.shields.io/badge/macOS-11%2B-7b6fcf?style=flat-square" alt="macOS 11+">
    <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-8c8496?style=flat-square" alt="License MIT"></a>
  </p>
</div>

## Preview

<table>
  <tr>
    <td align="center"><img src="assets/preview-watch.gif" width="380" alt="An orange tabby on a window corner watches the pointer"><br>Watching · Orange Tabby</td>
    <td align="center"><img src="assets/preview-hunt-level1.gif" width="380" alt="A ragdoll notices the pointer shaking"><br>Hunting · Ragdoll</td>
  </tr>
  <tr>
    <td align="center"><img src="assets/preview-hunt-level3.gif" width="380" alt="A tuxedo cat gets serious about the hunt"><br>Hunting, for real · Tuxedo</td>
    <td align="center"><img src="assets/preview-sleep.gif" width="380" alt="A Maine Coon dozes off on the window edge"><br>Napping · Maine Coon</td>
  </tr>
</table>

## What it does

- **Lounges** on the top-right corner of the window you're using, and moves over when you switch windows.
- **Watches** wherever your pointer goes.
- **Naps** when nothing's going on for a while, and sleeps more deeply the longer it's left alone.
- **Hunts** when you shake the pointer quickly. The longer you shake, the more seriously it takes the job.
- **Likes being petted.** Give it a gentle stroke with the pointer.
- **Nods along to music** when you turn it on in the menu.
- **Dresses up.** A Santa hat, a scarf, little wings: whatever it wears stays on, whatever it does.

There are a few more little details. We'll leave those for you to find!

Nine built-in skins, 15 interface languages.

## Nod Along to Music

Turn on **Nod Along to Music** in the menu, and the cat nods or sways to whatever your music player is playing. A song
wakes it from a nap, and it won't sleep deeply while the music's on. On macOS 14.2+ or Windows 11.

It listens to Spotify, NetEase Cloud Music, QQ Music and Soda Music, and on Windows also KuGou. Browsers, calls, games
and other apps aren't heard. MeltyCat analyses the sound on your computer and never records or saves it. On macOS it
asks once for permission to record system audio.

<p align="center"><img src="assets/preview-music.gif" width="380" alt="A Siberian cat on a window that plays music nods and sways its head to the beat while notes drift up"><br>Nod Along to Music · Siberian</p>

## Encounters

Turn on **Encounters…** in the menu, and a little crab sometimes sneaks over while your cat naps. Connect Claude
Code or Codex, and it also visits while your AI works on your request. Turn on the Paper Ball, and every file you
throw away drops onto the cat's head. You can add Encounters others made, or have your AI make one.

<table>
  <tr>
    <td align="center"><img src="assets/preview-encounters.gif" width="380" alt="A crab creeps toward a sleeping tuxedo cat, freezes when the cat peeks, holds its breath, and bolts home once the cat springs up"><br>Crab · Uni</td>
    <td align="center"><img src="assets/preview-paper-ball.gif" width="380" alt="A file is dragged to the trash and a paper ball drops onto a tabby's head, bounces off and rolls away along the window"><br>Paper Ball · Li Hua</td>
  </tr>
</table>

How it plays, and how to connect your AI: [Encounters](encounters/README.md).

## Make your own cat

On the [Skins page](https://meltycat.app/skins/), pick a cat, change its coat, eyes and markings, and dress it up:
a Santa hat, a scarf, round glasses, little wings, a bell on the tail. Then press **Take it home** and drop the
`.meltycat` file onto the **Change Skin…** window. Accessories need MeltyCat 0.6 or later.

<p align="center"><img src="assets/preview-skins.png" width="760" alt="A tuxedo cat in a beret, round glasses and a bow tie, a ragdoll with a ribbon, little wings and a bell collar, and an orange tabby in a Santa hat and scarf with a bell on its tail, lying along the top of a window"><br>Little Gentleman · Marshmallow · Christmas Orange</p>

### From a photo of your cat

1. Open the menu, choose **Change Skin…**, then click **Copy AI Guide**.
2. Paste the guide into an AI assistant that can read images, and attach photos of your cat. A front view of the face and a side view that shows the markings work best.
3. Drop the `.meltycat` file it gives you onto the Change Skin window, click **Choose File…**, or paste the text. Double-clicking the file works too. On Windows, launch MeltyCat once first so it can register the file type; if another app opens these files, use **Open with** and pick `meltycat.exe`.
4. Not quite right? Send the AI a screenshot of the preview and ask it to compare with the photo.

### Share it

Made a cat or an accessory others would like? Press **Share** on the Skins page: a short form, or a prompt for your
coding agent, adds it to [the gallery](https://github.com/viztopia/meltycat-cattery), and it shows up on the Skins
page for everyone.

The skin format, accessories included, is described in [skins/AI-GUIDE.md](skins/AI-GUIDE.md).

## Download and install

Grab the latest build from the [Releases page](../../releases/latest). Each release includes a `SHA256SUMS.txt` file for verifying downloads.

### Windows 10 / 11 (x64)

1. Download `meltycat-windows-x64.zip` and extract it to a folder you can write to. Preferences are saved next to the executable, so avoid `Program Files`.
2. Double-click `meltycat.exe`. No installer or extra runtime is needed.
3. The cat appears on your active window, and a cat icon appears in the system tray. Right-click it to change skins, open **Settings…** to adjust the cat's size or language, or exit. If you do not see the icon, check the hidden icons under the `^` arrow.
4. If Windows SmartScreen shows "Windows protected your PC", click **More info**, then **Run anyway**. The executable is not code-signed.

To uninstall, choose **Exit** from the tray menu and delete the folder. Imported skins are kept in `%APPDATA%\meltycat\skins`, which you can delete too.

### macOS 11+ (Apple silicon and Intel)

1. Download `meltycat-macos-universal.zip`, unzip it, and drag `meltycat.app` into **Applications**.
2. On first launch macOS may say the app cannot be verified, because it is not notarized. On macOS 15 or later, open **System Settings > Privacy & Security**, scroll to the Security section, and click **Open Anyway**. On earlier versions, right-click the app and choose **Open**.
3. The cat appears on your active window, and its menu lives in the menu bar, where you can change skins or quit. **Settings…** in that menu sets the cat's size, the language and more. The app does not show a Dock icon.

To uninstall, quit from the menu bar and move `meltycat.app` to the Trash. Imported skins are kept in `~/Library/Application Support/meltycat`, which you can delete too.

## Build from source

**Windows (x64):** install MSVC C++ Build Tools and a Windows SDK, run `build.cmd`, then open `build\meltycat.exe`.

**macOS:** install Xcode or the Xcode Command Line Tools, run `bash macos/build.sh`, then open `macos/build/meltycat.app`.

## License

MeltyCat is open source under the [MIT License](LICENSE). Use it, change it, share it, and make it your own cat.

Made something fun with MeltyCat, or want to work together? Tell us in [Issues](../../issues).

## Acknowledgments

Inspired by [BongoCat](https://github.com/ayangweb/BongoCat), [KuroCat](https://github.com/chanke17/KuroCat) and [kurocat](https://github.com/qianyiai/kurocat).
