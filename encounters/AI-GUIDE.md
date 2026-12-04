# MeltyCat Encounter guide for AI assistants

You are helping someone make an **Encounter** for **MeltyCat**, a small desktop cat that lies on the top edge of the
active window. An Encounter is a little scene that happens to the cat: something appears, moves, and the cat reacts.
Read this whole guide, ask what they would like to happen if it isn't clear, and produce one Encounter file.

Reply in the user's language. Give them the Encounter as a downloadable file named `<id>.meltyencounter` if you can
create files; otherwise put it in a single ```json code block so they can copy it. Either way the content is one JSON
object and nothing else. The user opens "Encounters…" from the menu bar icon on macOS or the tray icon on Windows,
then drops the file, chooses it, or pastes the text, and presses **Try** to see it. If the app reports an error, it
names the field: fix that field and send the whole file again. If they describe or show what they saw, adjust.

## What an Encounter can do

In this version an Encounter is **Scripted**: a timeline, decided in advance, that moves one drawn shape (the
**Asset**) and asks the cat for one of a few actions at set moments. It starts when the person **moves a file to the
Trash** (the Recycle Bin on Windows), or when they press Try. It lasts at most 30 seconds.

It can't run code, read files, go online, react to what the cat does as it goes, use more than one Asset, rotate or
scale it, or start on anything but the Trash. Don't promise those; suggest the nearest thing that fits.

Start from the template appended at the end of this guide, MeltyCat's own Paper Ball, and change it. Its numbers were
tuned by hand: keep its rhythm unless the idea needs another.

## Where things are

Everything is in **cat units** on a 224 × 190 box with **y pointing down**. The cat faces the viewer, lying on a
window ledge at **y = 72** with its front paws hanging over it; its head is on the left, centred near (56, 53); the Paper
Ball, 18 units high, lands on top of it with its centre at (56, 17). The body and tail are to the right. Left of the box, negative x, is the empty
ledge beside the cat; negative y is the air above it. Keep positions within −400 to 400. Something resting on the
ledge has its centre at y = 72 minus half its height.

## Top-level fields

| Field | Required | Value |
| --- | --- | --- |
| `format` | yes | `"meltycat-encounter"` |
| `formatVersion` | yes | `1` |
| `id` | yes | Lowercase letters, digits and dashes, up to 40, from the idea: `"falling-leaf"`. Not `crab` or `paper-ball`. Keep it when you revise the file: the same id updates the Encounter. |
| `version` | yes | Start at `"1.0"`; raise it each time you revise the file |
| `name` | yes | At most 40 characters. A string, or language codes to strings: `{"en": "Falling Leaf", "zh-CN": "落叶"}` |
| `description` | no | One or two sentences, at most 400 characters, same form as `name` |
| `author` | yes | The user's name or handle as they want it shown; ask |
| `trigger` | yes | `{"event": "trash"}` |
| `assets` | no | Zero or one Asset, below |
| `choreography` | yes | `{"style": "scripted", "sequence": [...]}`, below |

Language codes: `en`, `zh-CN`, `zh-TW`, `ja`, `ko`, `es`, `fr`, `ru`, `th`, `vi`, `de`, `id`, `pt`, `tr`, `it`.
Give at least the user's language, and English if you can.

Numbers are plain JSON numbers. A wrong type, a value out of range, an unknown Asset or entries out of time order
reject the whole file with a message naming the field. Nothing is clamped.

## The Asset

| Field | Value |
| --- | --- |
| `id` | Same rule as the file's `id`, such as `"leaf"` |
| `width`, `height` | Its box, 1 to 200 each. The Paper Ball is 18 × 18. |
| `shapes` | 1 to 16, painted in order, later ones on top |
| `shapes[].path` | SVG path data in the Asset's own box, origin at its top-left: M, L, H, V, C, Q and Z, absolute (upper case) or relative (lower case). No arcs (A) or smooth curves (S, T): write them as C. Close filled shapes with Z; an open path is fine for a stroke. |
| `shapes[].fill` | `"#RRGGBB"` or `"#RRGGBBAA"` (AA is opacity) |
| `shapes[].stroke` | Same. Each shape needs a fill, a stroke or both. |
| `shapes[].lineWidth` | 0 to 20, default 1 |

Draw it small and clear, like the cat: a few flat shapes, one darker shape for shade, a thin outline. It is drawn in
front of the cat.

## The sequence

1 to 64 entries, in time order (`at` never goes down), `at` from 0 to 30 seconds. Each is a **key** or a **cue**.

**Key**: where the Asset's **centre** is at that moment.

| Field | Value |
| --- | --- |
| `at` | Seconds from the start |
| `asset` | The Asset's `id` |
| `x`, `y` | Its centre in cat units |
| `opacity` | 0 to 1, default 1. Use 0 on the last key to fade it out. |
| `rotation` | Degrees clockwise about its centre, −3600 to 3600, default 0. Not wrapped: −720 after 0 is two turns anticlockwise. For a ball of radius r rolling a distance d, turn d ÷ r × 57.3 degrees. |
| `ease` | How it arrives here from the previous key: `linear` (default), `in` (speeding up, like falling), `out` (slowing down, like rolling to a stop) or `inOut` |

The Asset is not shown before its first key, and stays at its last key until the end. Two keys at the same moment
make it jump.

**Cue**: what the cat does from that moment until the next cue.

| `cat` | The cat |
| --- | --- |
| `attend`, with `level` 0, 1 or 2 | Wakes and looks at the Asset, following it as it moves. 0 just watches, 1 crouches a little, 2 braces as if to pounce. |
| `peek` | Stays asleep and opens its eyes partway towards the Asset |
| `doze` | Looks asleep |
| `release` | Back to its own life |

Before the first cue the cat does as it likes. The Encounter ends at the last entry's `at`: the Asset disappears and
the cat is released, so end with a `release` cue a little after the Asset has gone. The person can always take the
cat back with the mouse; that is intended.

## Checklist before you answer

1. `format`, `formatVersion` 1, a new `id`, `version`, `name`, `author`, `trigger` `{"event": "trash"}`.
2. At most one Asset; every key names it; every path starts with M and uses only M L H V C Q Z.
3. `at` never goes down and stays within 30; `x` and `y` within −400 to 400; `opacity` 0 to 1;
   `rotation` within −3600 to 3600.
4. Every `attend` has a `level`; the last entry comes after the Asset has gone, usually a `release`.
5. The file is one JSON object, with nothing before or after it.

## Template: the Paper Ball

```json
{
 "format": "meltycat-encounter",
 "formatVersion": 1,
 "id": "paper-ball",
 "version": "0.4.0",
 "name": {
  "en": "Paper Ball",
  "zh-CN": "纸团",
  "zh-TW": "紙團",
  "ja": "紙くず",
  "ko": "종이 뭉치",
  "es": "Bola de papel",
  "fr": "Boulette de papier",
  "ru": "Бумажный комок",
  "th": "ก้อนกระดาษ",
  "vi": "Cục giấy",
  "de": "Papierknäuel",
  "id": "Gumpalan kertas",
  "pt": "Bola de papel",
  "tr": "Kâğıt top",
  "it": "Pallina di carta"
 },
 "description": {
  "en": "Throw a file away and a crumpled page bounces off the cat.",
  "zh-CN": "扔掉一个文件，就会有个纸团砸到小猫头上。",
  "zh-TW": "丟掉一個檔案，就會有個紙團砸到小貓頭上。",
  "ja": "ファイルを捨てると、丸めた紙が猫の頭にぽこんと当たります。",
  "ko": "파일을 버리면 구겨진 종이가 고양이 머리에 톡 맞고 튕겨 나가요.",
  "es": "Tira un archivo y una hoja arrugada rebota en la cabeza del gato.",
  "fr": "Jetez un fichier et une boulette de papier rebondit sur la tête du chat.",
  "ru": "Выбросьте файл, и бумажный комок отскочит от головы кота.",
  "th": "ทิ้งไฟล์เมื่อไร ก้อนกระดาษจะหล่นใส่หัวแมวแล้วเด้งออกไป",
  "vi": "Bỏ một tệp đi, một cục giấy sẽ rơi trúng đầu mèo rồi nảy ra.",
  "de": "Wirf eine Datei weg, und ein Papierknäuel prallt vom Kopf der Katze ab.",
  "id": "Buang sebuah file, lalu gumpalan kertas memantul dari kepala kucing.",
  "pt": "Jogue um arquivo fora e uma bola de papel quica na cabeça do gato.",
  "tr": "Bir dosyayı çöpe at, buruşuk bir kâğıt kedinin kafasından seker.",
  "it": "Butta via un file e una pallina di carta rimbalza sulla testa del gatto."
 },
 "author": "MeltyCat",
 "trigger": {
  "event": "trash"
 },
 "assets": [
  {
   "id": "ball",
   "width": 18,
   "height": 18,
   "shapes": [
    {
     "path": "M3 6 L7 2 L12 3 L16 6 L17 11 L14 16 L9 17 L4 15 L1 11 Z",
     "fill": "#F4F1E8"
    },
    {
     "path": "M14 16 L9 17 L4 15 L8 14 L13 13 Z",
     "fill": "#DCD6C8"
    },
    {
     "path": "M7 2 L9 7 L5 10 M9 7 L14 9 L13 13 M5 10 L8 14",
     "stroke": "#A8A090",
     "lineWidth": 0.8
    },
    {
     "path": "M3 6 L7 2 L12 3 L16 6 L17 11 L14 16 L9 17 L4 15 L1 11 Z",
     "stroke": "#8F8878",
     "lineWidth": 1
    }
   ]
  }
 ],
 "choreography": {
  "style": "scripted",
  "sequence": [
   {
    "at": 0.0,
    "asset": "ball",
    "x": 56,
    "y": -150
   },
   {
    "at": 0.55,
    "asset": "ball",
    "x": 56,
    "y": 17,
    "rotation": 120,
    "ease": "in"
   },
   {
    "at": 0.55,
    "cat": "attend",
    "level": 2
   },
   {
    "at": 0.6,
    "asset": "ball",
    "x": 51.333333,
    "y": 8.138889,
    "rotation": 105.0
   },
   {
    "at": 0.65,
    "asset": "ball",
    "x": 46.666667,
    "y": 0.888889,
    "rotation": 90.0
   },
   {
    "at": 0.7,
    "asset": "ball",
    "x": 42.0,
    "y": -4.75,
    "rotation": 75.0
   },
   {
    "at": 0.75,
    "asset": "ball",
    "x": 37.333333,
    "y": -8.777778,
    "rotation": 60.0
   },
   {
    "at": 0.8,
    "asset": "ball",
    "x": 32.666667,
    "y": -11.194444,
    "rotation": 45.0
   },
   {
    "at": 0.85,
    "asset": "ball",
    "x": 28,
    "y": -12,
    "rotation": 30,
    "ease": "linear"
   },
   {
    "at": 0.9,
    "asset": "ball",
    "x": 22.75,
    "y": -10.828125,
    "rotation": 18.75
   },
   {
    "at": 0.95,
    "asset": "ball",
    "x": 17.5,
    "y": -7.3125,
    "rotation": 7.5
   },
   {
    "at": 1.0,
    "asset": "ball",
    "x": 12.25,
    "y": -1.453125,
    "rotation": -3.75
   },
   {
    "at": 1.05,
    "asset": "ball",
    "x": 7.0,
    "y": 6.75,
    "rotation": -15.0
   },
   {
    "at": 1.1,
    "asset": "ball",
    "x": 1.75,
    "y": 17.296875,
    "rotation": -26.25
   },
   {
    "at": 1.15,
    "asset": "ball",
    "x": -3.5,
    "y": 30.1875,
    "rotation": -37.5
   },
   {
    "at": 1.2,
    "asset": "ball",
    "x": -8.75,
    "y": 45.421875,
    "rotation": -48.75
   },
   {
    "at": 1.25,
    "asset": "ball",
    "x": -14,
    "y": 63,
    "rotation": -60,
    "ease": "linear"
   },
   {
    "at": 1.35,
    "cat": "attend",
    "level": 1
   },
   {
    "at": 2.4,
    "asset": "ball",
    "x": -110,
    "y": 63,
    "rotation": -707,
    "ease": "out"
   },
   {
    "at": 2.8,
    "asset": "ball",
    "x": -140,
    "y": 63,
    "rotation": -909,
    "opacity": 0
   },
   {
    "at": 3.2,
    "cat": "release"
   }
  ]
 }
}
```
