# meltycat.app

The website. `public/` is served as is by Cloudflare Pages (no build step, deploys on every push to `main`).

## The cat

The cat is drawn live in the page by `public/cat.js`, a line-for-line port of the app's
`macos/Sources/CatRenderer.swift`, `Animation.swift` and the `.meltycat` parser in `SkinSpec.swift`. It loads the
built-in skins from `public/skins/`, which are copies of `skins/*.meltycat`.

After a change to the renderer, the animation or a built-in skin:

1. Make the same change in `public/cat.js`, and copy the skins: `cp skins/*.meltycat website/public/skins/`.
2. Check the port against the app. This renders 42 poses for all nine skins in Swift, then draws them again in the
   browser with `cat.js` and lists the cells that differ:

   ```sh
   cd macos/Sources
   swiftc -O -swift-version 5 -framework CoreGraphics -framework ImageIO -framework CoreText \
     CatRenderer.swift Animation.swift Placement.swift Cadence.swift Localization.swift MenuIcon.swift SkinSpec.swift \
     SkinLibrary.swift Poof.swift Updates.swift Encounters.swift Scripted.swift CrabRenderer.swift Groove.swift \
     ../../website/port-check/main.swift -o /tmp/meltycat-port-check
   cd ../..
   mkdir -p /tmp/port-check && /tmp/meltycat-port-check . /tmp/port-check
   cp website/port-check/index.html website/public/cat.js /tmp/port-check/ && cp -R skins /tmp/port-check/
   python3 -m http.server 8766 --bind 127.0.0.1 --directory /tmp/port-check
   ```

   Open http://127.0.0.1:8766/. A faithful port differs only in anti-aliased edges: on 2026-12-05 (46 poses, nodding
   included) the worst cell had 166 pixels (of 206,080) off by more than 64, and the picture below the numbers shows reference, port and
   difference for the four worst cells.

## The small sprites

`sprites/` renders `heads.png`, `crab.png` and `poof.png` with the app's renderers:

```sh
cd macos/Sources
swiftc -O -swift-version 5 -framework CoreGraphics -framework ImageIO -framework CoreText \
  CatRenderer.swift Animation.swift Placement.swift Cadence.swift Localization.swift MenuIcon.swift SkinSpec.swift \
  SkinLibrary.swift Poof.swift Updates.swift Encounters.swift CrabRenderer.swift \
  ../../website/sprites/main.swift -o /tmp/meltycat-sprites
cd ../..
/tmp/meltycat-sprites . website/public/img
uv run --no-project --with pillow python -I website/sprites/towebp.py website/public/img
```

The skin order in `sprites/main.swift` and the `SKINS` list in `site.js` must match: the page finds each head by
its position.

## On a release

Update the version in `index.html` and `zh/index.html` (the line under the download buttons and the JSON-LD block)
and in `llms.txt` if the facts there changed.

## Languages

`index.html` (English) and `zh/index.html` (简体中文) hold the words; both load the shared `site.css` and `site.js`.
The few words the script writes itself (hints, terminal lines, cat names) are in the `TEXT` table at the top of
`site.js`, keyed by the page's `lang`. A change to the page's wording goes into both files; a new language is a
new folder, a `TEXT` entry, a menu item in every page, and a `sitemap.xml` entry with its `hreflang` links.
