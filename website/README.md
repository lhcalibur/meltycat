# meltycat.app

The website. `public/` is served as is by Cloudflare Pages (no build step); `sprites/` regenerates the cat, crab and
poof frames with the app's own renderer.

## Regenerate the frames

Run after a change to the renderer, the animation or a built-in skin:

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

Each cat frame is 224 × 230 cat units at 2× (40 units of headroom above the app's own canvas, so a hunting cat keeps
its ears). The page reads frames by position, so keep the sheet layouts and the skin order in `main.swift` and the
`SKINS` list in `index.html` in step.

## On a release

Update the version in `index.html` (the line under the download buttons and the JSON-LD block) and in `llms.txt` if
the facts there changed.
