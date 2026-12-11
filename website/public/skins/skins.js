{
// The Skins page. Browsing the cats and accessories changes nothing; Remix, or Try on, starts editing a copy, which
// lives only until you leave it: nothing is kept in the browser, so what you want to keep you take home. A cat taken
// home keeps its outfit, so opening the file again undresses and dresses it the same way.
const $ = id => document.getElementById(id);
const esc = s => String(s).replace(/[&<>"]/g, c => ({'&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;'})[c]);
const LANG = document.documentElement.lang === 'zh-CN' ? 'zh-CN' : 'en';
const name = v => typeof v === 'string' ? v : v[LANG] || v.en || v['zh-CN'];
const T = {
  en: {
    slots: {head: 'Head', face: 'Face', neck: 'Neck', back: 'Back', tail: 'Tail'},
    all: 'All', short: 'Shorthair', long: 'Longhair',
    earShape: 'Ear shape', ears: {plain: 'Upright', folded: 'Folded', tufted: 'Tufted'}, scottishFold: 'Scottish Fold',
    cantSave: "This cat can't be saved yet: ",
    foldedNeeds: 'This skin requires a build with folded-ear support. MeltyCat 0.6.3 and earlier cannot import it.',
    needs: 'Accessories show in MeltyCat 0.6 and later; older versions show the cat without them.',
    notSkin: "This file isn't a MeltyCat skin: ",
    wears: n => `wearing ${n}`,
    comesWith: (cat, n) => `${cat} comes with ${n} accessor${n > 1 ? 'ies' : 'y'}`,
    full: n => `${n} at most. Take one off first.`,
    noRoom: 'No room for that on this cat: it already wears too many shapes.',
    itemName: 'Name of this accessory', catName: 'Name', catBy: 'By', catLine: 'One line', catTags: 'Tags',
    anon: 'Cat staff', tagsHint: 'Up to 5, with commas',
    remix: 'Remix', tryOn: n => `Try on ${n}`, exit: 'Exit', add: 'Add',
    askExit: "You haven't taken it home yet. Exit and lose it?", exitAnyway: 'Exit anyway', takeHome: 'Take it home',
    myItem: 'My accessory', copyItem: 'Copy text', saveItem: 'Download this accessory', copyBare: 'Copy the bare cat', saveBare: 'Download the bare cat (no accessories)',
    pickCount: (n, room) => n ? `${n} chosen, room for ${room - n} more` : `Room for ${room} more`,
    itemCopied: 'Copied. Send it to a friend, or paste it into the form to share it.', notFile: "This file isn't a MeltyCat cat or accessory: ",
    noItemInReply: "That doesn't look like an accessory yet: paste the AI's whole reply.",
    badItem: msg => `That accessory can't be worn yet: ${msg}`, itemOn: n => `${n} is on the cat.`,
    submitPrompt: ({what, name, line, tags, data}) => {
      const cat = what === 'cat', thing = cat ? 'cat' : 'accessory', file = cat ? 'cats/<folder>/cat.meltycat' : 'accessories/<folder>/item.json';
      return `Please submit ${data ? `my MeltyCat ${thing} "${name}"` : `the MeltyCat ${thing} in the file I give you`} to the ${cat ? 'gallery' : 'wardrobe'} of the open-source repository meltycat-cattery (https://github.com/viztopia/meltycat-cattery).

Before you start, ask me ${data ? '' : "for the file if I haven't given it, "}for anything still blank below (if any). Also ask whether I'd like to star the repository ⭐ It makes the maker's day and helps more people find these cats.

Then follow the repository's README and do every step:
1. Fork and clone the repository (if it is already on this computer, update it to the latest main).
2. Add ${file} with ${data ? `the ${thing} below` : 'my file'}, and a meta.json beside it with the name, the line and the tags. The licence is CC-BY-4.0 unless I say otherwise; the date is today. The folder name uses only lowercase letters, digits and hyphens.
3. Run \`node --test tests/build.test.mjs && node scripts/build.mjs\` and fix what it reports until there are no errors.
4. Commit, open a pull request to viztopia/meltycat-cattery, and send me its link.

My ${thing}:
- Name: ${name || (data ? '(please fill in)' : '(please fill in; if blank, use the one in the file)')}
- One line: ${line || '(please fill in)'}
- Tags: ${tags || '(please fill in, up to 5)'}
${data ? `\n\`\`\`json\n${data}\n\`\`\`\n` : ''}`;
    },
    cat: 'Cat', myCat: 'My cat', wearing: list => 'Wearing: ' + list.join(', '),
    colors: {coat: 'Coat', face: 'Face', ear: 'Ears', tail: 'Tail', ruff: 'Ruff', iris: 'Eyes', pupil: 'Pupils', eyelid: 'Sleepy eyes', outline: 'Outline', faceOutline: 'Face outline', ruffEdge: 'Ruff outline', whisker: 'Whiskers', mouth: 'Mouth (chattering)'},
    parts: {head: 'Face', ear: 'Ears', body: 'Body', farPaw: 'Right front paw', nearPaw: 'Left front paw', paws: 'Paws', ruff: 'Ruff', tail: 'Tail'},
    roles: {main: 'Colour', band: 'Band', trim: 'Trim', metal: 'Metal', gem: 'Gem', stripe: 'Stripe', petal: 'Petals', center: 'Centre', frame: 'Frame', lens: 'Lenses', bell: 'Bell', lining: 'Lining', edge: 'Edge'},
    fur: 'Fur', moreColors: 'More colours', marks: n => `Markings (${n})`, mark: n => `Marking ${n}`, bands: 'Tail stripes', show: 'Show', hide: 'Hide',
    hatShape: 'Hat shape', rounded: 'Rounded', flat: 'Flat', chinFront: 'In front of the chin', chinBehind: 'Behind the chin',
    along: 'Along the tail', size: 'Size', across: 'Left–right', updown: 'Up–down', tilt: 'Tilt',
    dragHint: 'You can also tune it on the window: drag it to move it, drag a corner of the dashed box to resize it, and drag the orange dot to turn it.',
    takeOff: 'Take off',
    nodLater: 'Nods in preview',
    saved: file => `Saved ${file}`, copied: "Copied. Paste it into MeltyCat's Change Skin… window.",
    noCopy: "This browser won't copy here. Use Take it home to download the file instead.",
    picked: {cat: 'Your cat is copied. Paste it into the form.', item: 'The accessory is copied. Paste it into the form.'},
    wrongKind: {cat: "That's an accessory. Share it under Your accessory.", item: "That's a cat. Share it under Your cat."},
    copyNow: n => `Copy “${n}”`,
    steps: ['Press <b>Take it home</b> to save the .meltycat file, or <b>Copy text</b>.', 'In the MeltyCat menu, choose <b>Change Skin…</b>.',
      'Drop the file on that window or press <b>Choose File…</b>; you can also paste the text.', 'To change it later, drop the file on this page.'],
    itemHow: 'Wear it in MeltyCat',
    itemSteps: ['MeltyCat takes whole cats, so an accessory goes on a cat here first.',
      'Press <b>Try on</b> at the top right. For your own cat, press <b>Import</b> and open its .meltycat file, then add this with <b>+</b>.',
      'Press <b>Take it home</b> and drop the cat on MeltyCat\'s <b>Change Skin…</b> window.',
      'The accessory file you download opens on this page too: drop it here, or send it to a friend.'],
    poses: [['live', 'Awake'], ['asleep', 'Asleep'], ['hunt', 'Hunting'], ['nod', 'Nodding']],
    copiedWhat: {guide: 'AI guide copied. Paste it into your AI with a photo of your cat.', cat: 'Your cat is copied. Paste it into the form.', prompt: 'Prompt copied. Give it to your coding agent.',
      itemGuide: 'Accessory guide copied. Paste it into your AI and say what you would like.', item: 'The accessory is copied. Paste it into the form.', itemPrompt: 'Prompt copied. Give it to your coding agent.',
      fileCatPrompt: 'Prompt copied. Give it to your coding agent with the file.', fileItemPrompt: 'Prompt copied. Give it to your coding agent with the file.'},
    noSkinInReply: "That doesn't look like a cat yet: paste the AI's whole reply.",
    replyOn: 'Your new cat is on the window.',
    looks: [['left', 'Look left'], ['front', 'Face front'], ['right', 'Look right']],
  },
  'zh-CN': {
    slots: {head: '头顶', face: '脸部', neck: '脖子', back: '背上', tail: '尾巴'},
    all: '全部', short: '短毛', long: '长毛',
    earShape: '耳形', ears: {plain: '立耳', folded: '折耳', tufted: '簇毛耳'}, scottishFold: '折耳猫',
    cantSave: '这只猫还存不了：',
    foldedNeeds: '请用支持折耳的新版 MeltyCat 导入。0.6.3 及更早版本无法导入这份皮肤。',
    needs: '配饰要 MeltyCat 0.6 及以后才看得到，旧版本里猫会光着身子出现。',
    notSkin: '这个文件不是 MeltyCat 皮肤：',
    wears: n => `戴着 ${n} 件配饰`,
    comesWith: (cat, n) => `${cat} 自带了 ${n} 件配饰`,
    full: n => `最多 ${n} 件，先摘下一件。`,
    noRoom: '这只猫身上放不下这件了：形状太多。',
    itemName: '这件配饰的名字', catName: '名字', catBy: '作者', catLine: '一句话简介', catTags: '标签',
    anon: '无名铲屎官', tagsHint: '最多 5 个，用逗号分开',
    remix: '二创', tryOn: n => `试戴到「${n}」`, exit: '退出', add: '加一件',
    askExit: '还没带走，退出就没了。', exitAnyway: '直接退出', takeHome: '带它回家',
    myItem: '我的配饰', copyItem: '复制文本', saveItem: '下载这件配饰', copyBare: '复制猫本体', saveBare: '下载猫本体（不含配饰）',
    pickCount: (n, room) => n ? `已选 ${n} 件，还能选 ${room - n} 件` : `还能加 ${room} 件`,
    itemCopied: '复制好了，可以发给朋友，或者贴进投稿表单。', notFile: '这个文件不是 MeltyCat 的猫或配饰：',
    noItemInReply: '这里还没有配饰：把 AI 的整段回答都贴进来。',
    badItem: msg => `这件还穿不上：${msg}`, itemOn: n => `${n}穿上了。`,
    submitPrompt: ({what, name, line, tags, data}) => {
      const cat = what === 'cat', thing = cat ? '猫' : '配饰', file = cat ? 'cats/<文件夹>/cat.meltycat' : 'accessories/<文件夹>/item.json';
      return `请帮我把${data ? `我的 MeltyCat ${thing}「${name}」` : `我给你的文件里的 MeltyCat ${thing}`}投稿到开源项目 meltycat-cattery（https://github.com/viztopia/meltycat-cattery）的${cat ? '猫列表' : '衣柜'}。

开始之前，先问我：${data ? '' : '如果我还没给你文件，先要文件；'}下面没填的信息（如果有）。也顺便问问我要不要给这个仓库点个 Star ⭐ 作者会很开心，也能让更多人看到这些猫。

然后按仓库 README 完成以下全部步骤：
1. Fork 并 clone 这个仓库（电脑上已经有的话，先同步到最新的 main）。
2. 新建 ${file}，内容是${data ? `下面这${cat ? '只猫' : '件配饰'}` : '我给你的文件'}；旁边加一个 meta.json，写名字、介绍和标签。协议默认 CC-BY-4.0，除非我另外说明；日期写今天。文件夹名只用小写字母、数字和连字符。
3. 运行 \`node --test tests/build.test.mjs && node scripts/build.mjs\`，修好它报的问题，直到 0 报错。
4. 提交，向 viztopia/meltycat-cattery 发起 Pull Request，把 PR 链接发给我。

我的${thing}：
- 名字：${name || (data ? '（请填写）' : '（请填写；不填就用文件里的）')}
- 一句话介绍：${line || '（请填写）'}
- 标签：${tags || '（请填写，最多 5 个）'}
${data ? `\n\`\`\`json\n${data}\n\`\`\`\n` : ''}`;
    },
    cat: '猫', myCat: '我的猫', wearing: list => '戴着：' + list.join('、'),
    colors: {coat: '毛色', face: '脸', ear: '耳朵', tail: '尾巴', ruff: '围脖', iris: '眼睛', pupil: '瞳孔', eyelid: '睡眼', outline: '轮廓线', faceOutline: '脸的轮廓线', ruffEdge: '围脖轮廓线', whisker: '胡须', mouth: '嘴里（咔咔咔时）'},
    parts: {head: '脸上', ear: '耳朵', body: '身上', farPaw: '右前爪', nearPaw: '左前爪', paws: '爪子', ruff: '围脖', tail: '尾巴'},
    roles: {main: '颜色', band: '带子', trim: '镶边', metal: '金属', gem: '宝石', stripe: '条纹', petal: '花瓣', center: '花心', frame: '镜框', lens: '镜片', bell: '铃铛', lining: '内衬', edge: '边'},
    fur: '毛', moreColors: '更多颜色', marks: n => `花纹（${n}）`, mark: n => `花纹 ${n}`, bands: '尾巴条纹', show: '显示', hide: '隐藏',
    hatShape: '帽子的样子', rounded: '立体', flat: '平面', chinFront: '露在下巴前', chinBehind: '藏在下巴后',
    along: '在尾巴上', size: '大小', across: '左右', updown: '上下', tilt: '歪一点',
    dragHint: '也可以在左边窗口里调：拖它移动，拖虚线框的角改大小，拖上面的橙色圆点转。',
    takeOff: '摘下来',
    nodLater: '预览时才点头',
    saved: file => `已保存 ${file}`, copied: '复制好了，去 MeltyCat 的「换皮肤…」里粘贴。',
    noCopy: '这个浏览器不让复制，用「带它回家」下载文件吧。',
    picked: {cat: '你的猫复制好了，去表单里粘贴。', item: '配饰复制好了，去表单里粘贴。'},
    wrongKind: {cat: '这是一件配饰，请到「你的配饰」里投稿。', item: '这是一只猫，请到「你的猫」里投稿。'},
    copyNow: n => `复制「${n}」`,
    steps: ['点<b>带它回家</b>保存 .meltycat 文件，或者点<b>复制文本</b>。', '在 MeltyCat 的菜单里选<b>换皮肤…</b>。',
      '把文件拖进那个窗口，或者点<b>选择文件…</b>，也可以直接粘贴文本。', '以后想改，把文件拖进这个页面。'],
    itemHow: '戴到 App 里的猫身上',
    itemSteps: ['MeltyCat 只收整只猫，所以配饰要先在这里戴到猫身上。',
      '点右上角的<b>试戴</b>。想戴到自己的猫上，先点<b>导入</b>打开它的 .meltycat 文件，再用 <b>+</b> 加上这件。',
      '点<b>带它回家</b>，把猫拖进 MeltyCat 的<b>换皮肤…</b>窗口。',
      '下载的配饰文件也能在这个页面打开：拖进来就行，也可以发给朋友。'],
    poses: [['live', '平常'], ['asleep', '睡着'], ['hunt', '捕猎'], ['nod', '点头']],
    copiedWhat: {guide: 'AI 指南复制好了，连同猫的照片一起发给 AI。', cat: '你的猫复制好了，去表单里粘贴。', prompt: '提示词复制好了，交给你的 AI。',
      itemGuide: '配饰指南复制好了，发给 AI，再说你想要什么。', item: '配饰复制好了，去表单里粘贴。', itemPrompt: '提示词复制好了，交给你的 AI。',
      fileCatPrompt: '提示词复制好了，连同文件交给你的 AI。', fileItemPrompt: '提示词复制好了，连同文件交给你的 AI。'},
    noSkinInReply: '这里还没有猫：把 AI 的整段回答都贴进来。',
    replyOn: '你的新猫已经在窗口上了。',
    looks: [['left', '向左看'], ['front', '正脸'], ['right', '向右看']],
  },
}[LANG];

// Cats come from the Cattery data repo (github.com/viztopia/meltycat-cattery). If it can't be reached, the page still
// works with the app's own cats from this site, without their lines and dates.
const DATA = 'https://data.meltycat.app';
const BUILT_IN = ['tuxedo', 'orange-tabby', 'classic-tuxedo', 'black', 'li-hua', 'ragdoll', 'ragdoll-mix', 'maine-coon', 'siberian', 'scottish-fold'];
const localCat = id => ({id, url: `/skins/${id}.meltycat`, author: 'MeltyCat',
  name: id === 'scottish-fold' ? T.scottishFold : undefined});
let CATS = [];
async function loadCats() {
  try {
    const res = await fetch(`${DATA}/index.json`);
    if (!res.ok) throw new Error(res.status);
    const cats = (await res.json()).cats.map(c => ({id: c.id, url: `${DATA}/${c.file}`, name: name(c.name), author: c.author,
      desc: c.line ? name(c.line) : '', date: c.date, tags: (c.tags || []).map(name), licence: c.licence}));
    if (!cats.some(c => c.id === 'scottish-fold')) cats.push(localCat('scottish-fold'));
    return cats;
  } catch (e) {
    return BUILT_IN.map(localCat);
  }
}

// The wardrobe: the built-in items and the gallery's. A cat wears up to eight, anywhere. Gallery items come from the
// data repo's index; each is checked here as the repo checks it, and one that fails is left out. One brought in by file
// or from an AI joins for this visit only, worn on the cat being edited.
async function loadItems() {
  let gallery = [];
  try {
    const res = await fetch(`${DATA}/index.json`);
    if (res.ok) {
      const list = (await res.json()).accessories || [];
      gallery = (await Promise.all(list.map(async a => {
        try {
          const item = Wardrobe.checkItem(await fetch(`${DATA}/${a.file}`).then(r => r.json()));
          return {...item, id: a.id, name: a.name, author: a.author, date: a.date, line: a.line, tags: a.tags, licence: a.licence};
        } catch (e) { return null; }
      }))).filter(i => i && !Wardrobe.ITEMS.some(b => b.id === i.id));
    }
  } catch (e) {}
  LIB = [...BUILT, ...gallery];
}
const SLOT_NAME = T.slots;
const MAX = Wardrobe.MAX_WORN, RANGES = Wardrobe.RANGES;
// The built-in wardrobe's lines and tags, as the gallery's come from the data repo.
const z = (en, zh) => ({en, 'zh-CN': zh});
const TAG = {xmas: z('Christmas', '圣诞'), winter: z('Winter', '冬天'), cute: z('Cute', '可爱'), arty: z('Arty', '文艺'), dressy: z('Dressy', '隆重'), daily: z('Everyday', '日常')};
const ABOUT = {
  beret: [z('Put it on and you can paint. Probably.', '戴上就会画画了，大概。'), 'arty'],
  santa: [z('Open in December only.', '只在十二月营业。'), 'xmas'],
  crown: [z('Always the boss. Now there is proof.', '本来就是主子，现在有凭证了。'), 'dressy'],
  'head-bow': [z('Tied on. No running off now.', '系上了，就不许乱跑了。'), 'cute'],
  'ear-flower': [z("Picked by the road. Don't tell.", '路边摘的，别告诉别人。'), 'cute'],
  glasses: [z('Looks well read. Only ever walks on keyboards.', '看起来读过很多书，其实只会踩键盘。'), 'arty'],
  'star-clip': [z('Took a star down and pinned it by an ear.', '摘了一颗星星，别在耳朵边。'), 'cute'],
  'bow-tie': [z('Same as the one who checks the mirror three times.', '出门前照三次镜子的那位同款。'), 'dressy'],
  'bell-collar': [z('You will hear it wherever it goes.', '走到哪儿，你都听得见。'), 'daily'],
  scarf: [z('Taken off the needles halfway through.', '织到一半，被猫抢走了。'), 'winter'],
  capelet: [z("Put it on and it's off to the ball.", '披上它，就是去舞会的猫。'), 'dressy'],
  wings: [z("Can't fly. Gets onto the shelf a bit faster.", '飞不起来，但跳上柜子快了一点。'), 'cute'],
  'tail-ribbon': [z('The tail deserves something nice too.', '尾巴也要好看。'), 'cute'],
  'tail-bell': [z('Gives it away at the treat drawer.', '偷吃的时候会暴露。'), 'daily'],
};
const BUILT = Wardrobe.ITEMS.map(i => ({...i, author: 'MeltyCat', date: '2026-12-07',
  ...(ABOUT[i.id] ? {line: ABOUT[i.id][0], tags: [TAG[ABOUT[i.id][1]]]} : {})}));
let LIB = [...BUILT];
const find = id => LIB.find(i => i.id === id) || null;
const itemOf = w => find(w.item);
const isWorn = a => a.outfit !== undefined;
const ownOnly = list => (list || []).filter(a => a && !isWorn(a));
// A worn thing's colours, size, place and tilt live on its entry in the outfit, and so does what you call it while
// editing (`about`: name, maker, line), which starts as the item's own.
const tuneOf = n => state.outfit[n] || null;
function aboutOf(n) {
  const w = state.outfit[n], i = itemOf(w);
  // The maker starts empty: what's worn here is being made yours.
  return {name: name(i.name), author: '', line: i.line ? name(i.line) : '', tags: (i.tags || []).map(name).join(', '), ...(w.about || {})};
}
const dressed = outfit => Wardrobe.dress(outfit, find);
// Reads a skin's outfit and takes off what it put on. A worn thing the wardrobe no longer has stays on the cat as its own.
function undress(raw) {
  const o = raw.outfit, outfit = [], kept = new Set();
  delete raw.outfit;
  const entries = !o || typeof o !== 'object' ? [] : Array.isArray(o) ? o.map((w, n) => [n, w]) : Object.entries(o);
  for (const [key, w] of entries) {
    const clean = Wardrobe.cleanOutfit([w], find)[0];
    if (clean && outfit.length < MAX && !outfit.some(x => x.item === clean.item)) { outfit.push(clean); kept.add(String(key)); }
  }
  raw.accessories = (raw.accessories || []).flatMap(a => !a || !isWorn(a) ? [a] : kept.has(String(a.outfit)) ? [] : [(({outfit, ...rest}) => rest)(a)]);
  if (!raw.accessories.length) delete raw.accessories;
  return outfit;
}
const HEX = /^#[0-9A-Fa-f]{6}([0-9A-Fa-f]{2})?$/;
const hex7 = c => typeof c === 'string' && HEX.test(c) ? c.slice(0, 7) : '#000000';
const LONG_ONLY = ['ear', 'ruff', 'tail'];
const HEAD_TO_TAIL = ['head', 'ear', 'ruff', 'body', 'farPaw', 'nearPaw', 'paws', 'tail'];

// `state` is the cat on the stage. Browsing, it's the chosen gallery cat as its card shows it; editing, it's the copy
// being changed, with its own line (`desc`).
let state = {cat: null, raw: null, hidden: [], outfit: [], desc: ''};
let editing = false, previewing = false, tab = 'cats', pick = null, chosen = null, kept = null;
// While editing the cat holds still so what you place stays put; previewing lets it move as it does at home.
const holding = () => editing && !previewing;

// The page's halftone: dots on a 45° grid, largest at the top left and shrinking to nothing across the page. The dots
// stay put; the paper and the dots breathe together, slowly, through soft pairs of colours, ten seconds from one pair to
// the next. With reduced motion the page stays on the first pair.
const still = matchMedia('(prefers-reduced-motion: reduce)');
const PAIRS = [ // [paper, dots]
  [[251, 245, 238], [244, 166, 150]], // warm paper, peach
  [[251, 242, 243], [238, 152, 176]], // blush, pink
  [[246, 243, 251], [182, 164, 232]], // lavender mist, lavender
  [[234, 243, 252], [110, 168, 232]], // sky mist, sky
  [[235, 247, 238], [104, 190, 140]], // mint, leaf
  [[251, 247, 232], [236, 192, 112]], // butter, honey
], PAIR_SECONDS = 10;
function tint(t) {
  const p = (t / PAIR_SECONDS) % PAIRS.length, i = Math.floor(p), k = (1 - Math.cos((p - i) * Math.PI)) / 2;
  const a = PAIRS[i], b = PAIRS[(i + 1) % PAIRS.length];
  return [0, 1].map(m => a[m].map((v, n) => Math.round(v + (b[m][n] - v) * k)));
}
let dotsAt = 0;
function halftone(ms = 0) {
  const c = $('halftone'), d = devicePixelRatio || 1, W = innerWidth, H = innerHeight;
  if (c.width !== Math.round(W * d) || c.height !== Math.round(H * d)) { c.width = Math.round(W * d); c.height = Math.round(H * d); }
  const g = c.getContext('2d');
  g.setTransform(d, 0, 0, d, 0, 0);
  const [paper, dots] = tint(ms / 1000);
  g.fillStyle = `rgb(${paper.join(',')})`;
  g.fillRect(0, 0, W, H);
  g.fillStyle = `rgba(${dots.join(',')},.42)`;
  const step = 16, max = step * .4, reach = (W + H) * .62;
  g.beginPath();
  // Rows half a step apart, every other one shifted half a step: a square grid turned 45°.
  for (let j = 0, y = 0; y <= H + step; j++, y += step / 2) {
    for (let x = (j % 2) * step / 2; x <= W + step; x += step) {
      const f = 1 - (x + y) / reach;
      if (f <= 0) break;
      const r = max * Math.pow(f, 1.35);
      if (r < .35) continue;
      g.moveTo(x + r, y); g.arc(x, y, r, 0, Math.PI * 2);
    }
  }
  g.fill();
}
// The colour moves so slowly that a few redraws a second look continuous.
function breathe(ms) {
  if (still.matches) { halftone(0); return; }
  if (ms - dotsAt > 200) { dotsAt = ms; halftone(ms); }
  requestAnimationFrame(breathe);
}
requestAnimationFrame(breathe);
addEventListener('resize', () => { if (still.matches) halftone(0); });
let spec = null, specError = null, focus = 'cat';
const fits = m => state.raw.body === 'longhair' || !LONG_ONLY.includes(m.part);
const toast = msg => { const t = $('toast'); t.textContent = msg; t.classList.add('on'); clearTimeout(toast.t); toast.t = setTimeout(() => t.classList.remove('on'), 2200); };

// Tags are typed as one line, split at commas, five at most, as the share forms take them.
const splitTags = text => String(text || '').split(/[,，、]/).map(t => t.trim()).filter(Boolean).slice(0, 5);
function output(forFile = true, st = state) {
  const raw = JSON.parse(JSON.stringify(st.raw));
  raw.format = 'meltycat-skin';
  raw.formatVersion = 1;
  raw.marks = (raw.marks || []).filter((m, i) => !st.hidden.includes(i) && (raw.body === 'longhair' || !LONG_ONLY.includes(m.part)));
  if (raw.body === 'longhair' || st.hidden.includes('bands')) delete raw.tailBands;
  raw.accessories = [...ownOnly(raw.accessories), ...dressed(st.outfit)];
  if (!raw.accessories.length) delete raw.accessories;
  if (st.outfit.length) raw.outfit = st.outfit.map(({about, ...w}) => w); else delete raw.outfit;
  if (forFile) raw.author = raw.author || T.anon;
  return raw;
}
// Undo, while editing. Each edit, once it has settled for a moment, leaves the state before it on a stack; a drag or a
// slider pull is one step. The stack starts afresh each time editing starts.
const undoStack = [];
let lastSnap = null, snapTimer = 0;
const snap = () => JSON.stringify({raw: state.raw, hidden: state.hidden, outfit: state.outfit, desc: state.desc, tags: state.tags});
function checkpoint() {
  const now = snap();
  if (lastSnap !== null && now !== lastSnap) { undoStack.push(lastSnap); if (undoStack.length > 60) undoStack.shift(); }
  lastSnap = now;
  syncUndo();
}
const canUndo = () => undoStack.length > 0 || (lastSnap !== null && snap() !== lastSnap);
function syncUndo() { for (const b of document.querySelectorAll('.undo')) b.disabled = previewing || !canUndo(); }
function undo() {
  clearTimeout(snapTimer);
  const target = lastSnap !== null && snap() !== lastSnap ? lastSnap : undoStack.pop();
  // The button shows at once whether there's more to undo; waiting for the settle timer left it lit after the last step.
  if (!target) { syncUndo(); return; }
  lastSnap = target;
  state = {...state, ...JSON.parse(target)};
  $('name').value = state.raw.name || '';
  if (focus !== 'cat' && !state.outfit[focus]) focus = 'cat';
  refresh();
  syncUndo();
}
for (const b of document.querySelectorAll('.undo')) b.addEventListener('click', undo);
addEventListener('keydown', e => {
  if (holding() && (e.metaKey || e.ctrlKey) && !e.shiftKey && !e.altKey && e.key.toLowerCase() === 'z' && !e.target.closest?.('input:not([type=range]):not([type=color]), textarea')) {
    e.preventDefault(); undo();
  }
});
// Leaving an edit asks first only if there's something not yet taken home: changed since it started, or since it was
// last downloaded, copied or shared. `kept` is that last state; null when nothing of it exists anywhere else yet.
const unsaved = () => editing && snap() !== kept;
const markKept = () => { kept = snap(); };
addEventListener('beforeunload', e => { if (unsaved()) { e.preventDefault(); e.returnValue = ''; } });
function rebuild() {
  clearTimeout(snapTimer);
  if (editing) snapTimer = setTimeout(checkpoint, 400);
  try { spec = MeltyCat.parseSkin(JSON.stringify(output(false))); specError = null; } catch (e) { specError = e.message; }
  drawn = '';
  $('takeNote').textContent = specError ? T.cantSave + specError : !standIn() && spec?.ears === 'folded' ? T.foldedNeeds : '';
  $('takeNote').classList.toggle('bad', !!specError);
  $('download').disabled = $('copy').disabled = !!specError;
}
// The stage's window shows what's chosen: the cat's name, line, maker and tags, or, on the accessories, the accessory's.
function renderDesc() {
  const cat = CATS.find(c => c.id === state.cat), item = standIn() && find(pick);
  const about = item ? {name: name(item.name), desc: item.line ? name(item.line) : '', by: item.author, date: item.date, tags: (item.tags || []).map(name), licence: item.licence}
    : {name: state.raw?.name || '', desc: state.desc, by: editing ? state.raw?.author || T.anon : cat?.author, date: editing ? '' : cat?.date, tags: splitTags(state.tags), licence: editing ? '' : cat?.licence};
  $('name').readOnly = !editing;
  if (document.activeElement !== $('name')) $('name').value = about.name;
  $('page').classList.toggle('told', !!about.desc);
  $('desc').textContent = about.desc || '';
  $('by').textContent = [about.by && `by ${about.by}`, about.date, about.licence && licenceName(about.licence)].filter(Boolean).join(' · ');
  $('tags').innerHTML = about.tags.map(t => `<span>#${esc(t)}</span>`).join('');
}
const licenceName = l => l.replace(/-/g, ' ').replace(' 1.0', '');
function refresh() { rebuild(); renderWorn(); renderTune(); markCats(); renderDesc(); syncButtons(); }

// Raw skins, fetched once.
const raws = {};
async function rawOf(cat) {
  if (!raws[cat.id]) {
    const raw = await fetch(cat.url).then(r => r.json());
    const outfit = undress(raw);
    if (outfit.length) cat.outfit = outfit;
    if (cat.name) raw.name = cat.name;
    if (cat.outfit) raw.accessories = [...ownOnly(raw.accessories), ...dressed(cat.outfit)];
    raws[cat.id] = raw;
  }
  return JSON.parse(JSON.stringify(raws[cat.id]));
}

// Choosing a cat takes it as its card shows it: with its outfit, or with nothing on.
async function cardState(cat) {
  const raw = await rawOf(cat);
  raw.accessories = ownOnly(raw.accessories);
  if (!raw.accessories.length) delete raw.accessories;
  return {cat: cat.id, raw, hidden: [], outfit: Wardrobe.cleanOutfit(cat.outfit, find), desc: cat.desc || '', tags: (cat.tags || []).join(', ')};
}
async function chooseCat(cat) {
  chosen = cat.id;
  state = await cardState(cat);
  focus = 'cat';
  refresh();
}

// Editing starts from the chosen cat, wearing the chosen accessory if it came from Try on, or from a cat brought in.
function startEdit(then = 'cat', fresh = false) {
  editing = true;
  previewing = false;
  // A remix of a gallery cat is yours: the maker starts empty, and a file left so reads "Cat staff".
  if (state.cat) delete state.raw.author;
  focus = then;
  startUndo();
  // A cat or accessory brought in from an AI's reply exists nowhere else yet, so leaving it asks even before a change.
  kept = fresh ? null : snap();
  showMode();
}
function tryOn(item) {
  const on = state.outfit.findIndex(w => w.item === item.id);
  if (on >= 0) { startEdit(on); return true; }
  const no = wear(item);
  if (no) { toast(no); return false; }
  startEdit(state.outfit.length - 1);
  return true;
}
function leave() {
  editing = false;
  previewing = false;
  kept = null;
  tab = 'cats';
  showMode();
  chooseCat(CATS.find(c => c.id === chosen) || CATS[0]).then(() => document.querySelector('#catGrid .card[aria-pressed=true]')?.scrollIntoView({block: 'nearest'}));
}
// Leaving with something not taken home offers to take it home on the way out.
const takeHomeThen = then => [T.takeHome, () => { $('download').click(); then(); }];
const exitEdit = () => unsaved() ? ask(T.askExit, T.exitAnyway, leave, takeHomeThen(leave)) : leave();

// A cat from a file or an AI's reply goes straight into editing.
function openText(text, fresh = false) {
  let raw;
  try { MeltyCat.parseSkin(text); raw = JSON.parse(text); } catch (e) { toast(T.notSkin + e.message); return false; }
  const outfit = Wardrobe.cleanOutfit(undress(raw), find);
  raw.accessories = ownOnly(raw.accessories);
  if (!raw.accessories.length) delete raw.accessories;
  state = {cat: null, raw, hidden: [], outfit, desc: '', tags: ''};
  startEdit('cat', fresh);
  refresh();
  return true;
}

// Pictures. A cat card is the skin drawn once and cropped to its painted pixels; an item card is the item on the
// current cat, cropped around where it differs from the bare cat.
function paint(raw, u, ox, oy, w, h, pose, under) {
  const c = document.createElement('canvas');
  c.width = w; c.height = h;
  const g = c.getContext('2d', {willReadFrequently: true});
  g.setTransform(u, 0, 0, u, ox, oy);
  if (under) under(g);
  MeltyCat.draw(g, pose || MeltyCat.newPose({x: 40, y: 60}), MeltyCat.parseSkin(JSON.stringify(raw)), 24);
  return c;
}
function bounds(data, W, H, test) {
  let x0 = W, y0 = H, x1 = -1, y1 = -1;
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    if (test((y * W + x) * 4)) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
  }
  return x1 < 0 ? null : {x0, y0, x1, y1};
}
// Every card uses one pose and one frame, the cat at rest on the window corner as on the stage, so cats line up.
let REST = null, FRAME = null;
function restPose() {
  if (REST) return REST;
  // A fixed random keeps every card in the same instant, and a cursor that drifts keeps the cat awake.
  const a = new MeltyCat.Animation(() => .5);
  let c = {x: 40, y: 150};
  let p = null;
  for (let i = 0; i <= 90; i++) { const t = i / 30; c = {x: 40 + i * .3, y: 150}; a.observe(t, c, t, 1, false); a.lastActivity = t; p = a.sample(t, c, 1, false); }
  // The tail hangs straight down, between swings, so short and long tails read alike.
  p.swing = 0; p.curl = 0; p.tailMotion = 0;
  return REST = p;
}
function frame() {
  if (FRAME) return FRAME;
  const W = 400, H = 420, O = 80, d = paint(GHOST, 1, O, O, W, H, restPose()).getContext('2d').getImageData(0, 0, W, H).data;
  const b = bounds(d, W, H, n => d[n + 3] > 10);
  // Room above the head for hats and to the right and below for long tails.
  return FRAME = {x: b.x0 - O - 8, y: b.y0 - O - 26, w: b.x1 - b.x0 + 34, h: b.y1 - b.y0 + 40};
}
// A small copy of the stage's frosted window: its top edge is the perch at y 72 and its right edge at x 152, in cat
// units; its left edge sits just inside the card so the dots and lines show.
function windowUnder(f) {
  return g => {
    const x = -300, y = 72, w = 152 - x, left = f.x + 12;
    g.save();
    g.beginPath(); g.roundRect(x, y, w, 300, 13);
    g.shadowColor = 'rgba(30,15,70,.22)'; g.shadowBlur = 16; g.shadowOffsetY = 6;
    g.fillStyle = 'rgba(255,251,246,.72)'; g.fill();
    g.shadowColor = 'transparent';
    g.lineWidth = 1.4; g.strokeStyle = 'rgba(255,255,255,.95)'; g.stroke();
    g.fillStyle = 'rgba(29,27,46,.09)';
    for (const [dy, len] of [[22, .45], [32, .75], [42, .6]]) { g.beginPath(); g.roundRect(left, y + dy, (152 - 12 - left) * len, 4.5, 2.25); g.fill(); }
    g.restore();
  };
}
function catPic(raw) {
  try {
    const f = frame(), px = 240, u = px / Math.max(f.w, f.h);
    const ox = (px - f.w * u) / 2 - f.x * u, oy = (px - f.h * u) / 2 - f.y * u;
    return paint(raw, u, ox, oy, px, px, restPose(), windowUnder(f)).toDataURL();
  } catch (e) { return ''; }
}
// Item cards show the item on a stand-in cat drawn as a line sketch, once per item whatever cat is chosen.
const GHOST = {format: 'meltycat-skin', formatVersion: 1, name: 'ghost', body: 'shorthair',
  palette: {coat: '#ECE3D8', iris: '#ECE3D8', pupil: '#ECE3D8', eyelid: '#ECE3D8', outline: '#1D1B2E', mouth: '#ECE3D8', whisker: '#00000000', crease: '#00000000'}};
const pics = {};
const CLEAR_PALETTE = Object.fromEntries(Object.keys(GHOST.palette).concat(['face', 'ear', 'tail', 'ruff', 'faceOutline', 'ruffEdge']).map(k => [k, '#00000000']));
// Where each item changes the stand-in cat; every item of a slot is framed by the union of its slot, so the cat
// stays the same size across a category.
const W0 = 260, H0 = 300, O0 = 18;
let bare = null;
const reach = {};
function itemReach(item) {
  if (reach[item.id] !== undefined) return reach[item.id];
  bare = bare || paint(GHOST, 1, O0, O0, W0, H0).getContext('2d').getImageData(0, 0, W0, H0).data;
  const a = bare, b = paint({...GHOST, accessories: dressed([{item: item.id}])}, 1, O0, O0, W0, H0).getContext('2d').getImageData(0, 0, W0, H0).data;
  return reach[item.id] = bounds(a, W0, H0, n => Math.abs(a[n] - b[n]) + Math.abs(a[n + 1] - b[n + 1]) + Math.abs(a[n + 2] - b[n + 2]) + Math.abs(a[n + 3] - b[n + 3]) > 40);
}
const slotFrames = {};
function slotFrame(slot) {
  if (slotFrames[slot]) return slotFrames[slot];
  const rs = LIB.filter(i => i.slot === slot).map(itemReach).filter(Boolean);
  const x0 = Math.min(...rs.map(r => r.x0)), y0 = Math.min(...rs.map(r => r.y0)), x1 = Math.max(...rs.map(r => r.x1)), y1 = Math.max(...rs.map(r => r.y1));
  return slotFrames[slot] = {size: Math.max(x1 - x0, y1 - y0) * 1.15 + 16, cx: (x0 + x1) / 2 - O0, cy: (y0 + y1) / 2 - O0};
}
function itemPic(item) {
  if (pics[item.id] !== undefined) return pics[item.id];
  let url = '';
  try {
    const {size, cx, cy} = slotFrame(item.slot), px = 200, u = px / size, ox = -(cx - size / 2) * u, oy = -(cy - size / 2) * u;
    const worn = dressed([{item: item.id}]);
    const pic = paint({...GHOST, accessories: worn}, u, ox, oy, px, px);
    const g = pic.getContext('2d'), out = g.getImageData(0, 0, px, px), d = out.data;
    // The item alone, solid, on a clear cat: wherever it isn't, the picture is the stand-in, kept at 45% like glass.
    const m = paint({...GHOST, palette: CLEAR_PALETTE, accessories: worn.map(a => ({...a, color: '#000000'}))}, u, ox, oy, px, px).getContext('2d').getImageData(0, 0, px, px).data;
    for (let n = 0; n < d.length; n += 4) d[n + 3] = Math.round(d[n + 3] * (.45 + .55 * m[n + 3] / 255));
    g.putImageData(out, 0, 0);
    url = pic.toDataURL();
  } catch (e) {}
  return pics[item.id] = url;
}

// The cat gallery.
let catFilter = 'all';
const CAT_FILTERS = [['all', T.all], ['shorthair', T.short], ['longhair', T.long]];
function renderCatFilters() {
  $('catFilters').innerHTML = CAT_FILTERS.map(([id, label]) => `<button type="button" class="chip" data-f="${id}" aria-pressed="${id === catFilter}">${label}</button>`).join('');
}
$('catFilters').addEventListener('click', e => {
  const b = e.target.closest('[data-f]');
  if (!b) return;
  catFilter = b.dataset.f; renderCatFilters(); renderCats();
});
async function renderCats() {
  const list = CATS.filter(c => catFilter === 'all' || c.body === catFilter);
  $('catGrid').innerHTML = list.map(c => `<button type="button" class="card" data-c="${c.id}" aria-pressed="${c.id === chosen}">
    <span class="pic"><img alt="" data-pic="${c.id}">${c.outfit ? `<span class="count" title="${esc(T.wears(c.outfit.length))}"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="${HANGER}"/></svg><span class="vh">${esc(T.wears(c.outfit.length))}</span><span aria-hidden="true">${c.outfit.length}</span></span>` : ''}</span>
    <span class="txt"><b data-n="${c.id}">${esc(c.name || '')}</b>
      <span class="meta"><span>${c.author ? `by ${esc(c.author)}` : ''}</span>${c.date ? `<span>${esc(c.date.slice(5))}</span>` : ''}</span></span></button>`).join('');
  for (const c of list) {
    rawOf(c).then(raw => {
      c.body = raw.body;
      if (!c.name) { c.name = raw.name; const n = document.querySelector(`[data-n="${c.id}"]`); if (n) n.textContent = raw.name; }
      if (!c.pic) c.pic = catPic(raw);
      const img = document.querySelector(`[data-pic="${c.id}"]`);
      if (img) img.src = c.pic;
    }).catch(() => {});
  }
}
function markCats() { document.querySelectorAll('#catGrid .card').forEach(b => b.setAttribute('aria-pressed', b.dataset.c === chosen)); }
$('catGrid').addEventListener('click', e => {
  const b = e.target.closest('.card');
  if (!b) return;
  const cat = CATS.find(c => c.id === b.dataset.c);
  chooseCat(cat).then(() => { if (cat.outfit) toast(T.comesWith(cat.name, cat.outfit.length)); });
});

// The accessories: a gallery to look at, and the same cards in the picker that adds one while editing. Ones brought in
// this visit show only in the picker.
let itemFilter = 'all';
function renderItemFilters() {
  const html = [['all', T.all], ...Wardrobe.SLOTS.map(s => [s.id, SLOT_NAME[s.id]])]
    .map(([id, label]) => `<button type="button" class="chip" data-f="${id}" aria-pressed="${id === itemFilter}">${esc(label)}</button>`).join('');
  $('itemFilters').innerHTML = $('pickFilters').innerHTML = html;
}
for (const id of ['itemFilters', 'pickFilters']) $(id).addEventListener('click', e => {
  const b = e.target.closest('[data-f]');
  if (!b) return;
  itemFilter = b.dataset.f; renderItemFilters(); renderItems(); renderPicker();
});
// `look` says how a card shows: 'on' (chosen), 'worn' (already on the cat, in the picker), or ''.
function itemCards(list, look) {
  return list.filter(i => itemFilter === 'all' || i.slot === itemFilter).map(i => {
    const how = look(i), on = !!how;
    return `<div class="cardwrap"><button type="button" class="card" data-i="${esc(i.id)}" aria-pressed="${on}"${how === 'worn' ? ' aria-disabled="true"' : ''}>
      <span class="pic"><img alt="" src="${itemPic(i)}"><span class="slot">${esc(SLOT_NAME[i.slot])}</span>${on && editing ? `<span class="on" aria-hidden="true"><svg viewBox="0 0 24 24"><path d="M5 12.5l4.5 4.5L19 7.5"/></svg></span>` : ''}</span>
      <span class="txt"><b>${esc(name(i.name))}</b><span class="meta"><span>${i.author ? `by ${esc(i.author)}` : ''}</span>${i.date ? `<span>${esc(i.date.slice(5))}</span>` : ''}</span></span></button></div>`;
  }).join('');
}
function renderItems() {
  if ($('items').hidden) return;
  $('itemGrid').innerHTML = itemCards(LIB.filter(i => !i.imported), i => i.id === pick ? 'on' : '');
}
$('itemGrid').addEventListener('click', e => {
  const b = e.target.closest('.card');
  if (!b) return;
  pick = b.dataset.i;
  document.querySelectorAll('#itemGrid .card').forEach(c => c.setAttribute('aria-pressed', c.dataset.i === pick));
  standInSpecs(); renderDesc(); syncButtons();
});
// The picker takes several at once, up to the eight; what's already on shows ticked and stays as it is.
let picked = [];
function renderPicker() {
  if (!$('pick').open) return;
  const room = MAX - state.outfit.length;
  $('pickGrid').innerHTML = itemCards(LIB, i => state.outfit.some(w => w.item === i.id) ? 'worn' : picked.includes(i.id) ? 'on' : '');
  $('pickCount').textContent = T.pickCount(picked.length, room);
  $('pickOk').disabled = !picked.length;
}
function openPicker() { picked = []; $('pick').showModal(); renderPicker(); }
$('pickGrid').addEventListener('click', e => {
  const b = e.target.closest('.card');
  if (!b || b.getAttribute('aria-disabled') === 'true') return;
  const id = b.dataset.i;
  if (picked.includes(id)) picked = picked.filter(x => x !== id);
  else if (state.outfit.length + picked.length >= MAX) { toast(T.full(MAX)); return; }
  else picked.push(id);
  renderPicker();
});
$('pickOk').addEventListener('click', () => {
  for (const id of picked) { const no = wear(find(id)); if (no) { toast(no); break; } }
  picked = [];
  $('pick').close();
  refresh();
});
$('pickMake').addEventListener('click', () => { $('pick').close(); openGuide('make', 'item'); });
// Wears an item over whatever the cat has on, if there's room: eight things, and the skin's 200 accessory shapes.
// Returns why not, or nothing once it's on.
function wear(item) {
  if (state.outfit.length >= MAX) return T.full(MAX);
  const next = [...state.outfit, {item: item.id}];
  if (ownOnly(state.raw.accessories).length + dressed(next).length > 200) return T.noRoom;
  state.outfit = next;
  focus = next.length - 1;
  return '';
}
function takeOff(n) {
  state.outfit.splice(n, 1);
  if (focus === n) focus = 'cat'; else if (typeof focus === 'number' && focus > n) focus--;
}

// Editing: the bench turns from the galleries into the controls for the cat and each thing it wears, and a + to add.
function renderWorn() {
  if (!state.raw) return;
  const chips = [['cat', T.cat, state.raw.name || T.myCat], ...state.outfit.map((w, n) => [n, SLOT_NAME[itemOf(w).slot], aboutOf(n).name])];
  if (!chips.some(([id]) => id === focus)) focus = 'cat';
  $('worn').innerHTML = chips.map(([id, where, what]) =>
    `<button type="button" class="chip" role="tab" data-w="${id}" aria-selected="${focus === id}" aria-pressed="${focus === id}"><small>${esc(where)}</small>${esc(what)}</button>`).join('')
    + (state.outfit.length < MAX ? `<button type="button" class="chip add" data-add aria-label="${esc(T.add)}" title="${esc(T.add)}"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 5v14M5 12h14"/></svg></button>` : '');
  $('wearing').textContent = !standIn() && chips.length > 1 ? T.wearing(chips.slice(1).map(c => c[2])) : '';
}
$('worn').addEventListener('click', e => {
  if (e.target.closest('[data-add]')) { openPicker(); return; }
  const b = e.target.closest('[data-w]');
  if (!b) return;
  focus = b.dataset.w === 'cat' ? 'cat' : +b.dataset.w;
  renderWorn(); renderTune();
});
// Both edit buttons, by the stage and by the tabs, say the same: Remix on the cats, Try on on the accessories, Exit
// while editing.
const EDIT_BUTTONS = [$('tuneBtn'), $('tuneTop')];
const PENCIL = 'M4 20h4L19 9l-4-4L4 16v4zM13.5 6.5l4 4', CROSS = 'M6 6l12 12M18 6 6 18';
const HANGER = 'M10 6.5a2 2 0 1 1 2.6 1.9c-.4.1-.6.5-.6.9v.7m0 0 8.4 6c.9.6.5 2-.6 2H4.2c-1.1 0-1.5-1.4-.6-2L12 10';
function syncButtons() {
  const label = editing ? T.exit : tab === 'items' ? T.tryOn(state.raw?.name || T.myCat) : T.remix;
  for (const b of EDIT_BUTTONS) {
    b.hidden = !editing && tab === 'items' && !pick;
    b.setAttribute('aria-pressed', editing);
    b.querySelector('span').textContent = label;
    b.querySelector('.ico').innerHTML = `<path d="${editing ? CROSS : tab === 'items' ? HANGER : PENCIL}"/>`;
  }
}
for (const b of EDIT_BUTTONS) b.addEventListener('click', () => {
  if (!state.raw) return;
  if (editing) exitEdit();
  else if (tab === 'items') { if (pick) tryOn(find(pick)); }
  else startEdit();
});

function swatch(label, color, attrs) {
  const c = hex7(color);
  return `<label class="sw"><i style="background:${c}"></i>${esc(label)}<input type="color" value="${c}" ${attrs}></label>`;
}
function slider(label, key, value, min, max, step, unit, slot) {
  value = Math.min(max, Math.max(min, +value || 0));
  const show = v => unit === '%' ? Math.round(v * 100) + '%' : unit === '°' ? Math.round(v) + '°' : (v > 0 ? '+' : '') + (+v).toFixed(step < 1 ? 1 : 0);
  return `<label class="slider"><span>${label}</span><input type="range" min="${min}" max="${max}" step="${step}" value="${value}" data-s="${slot}" data-k="${key}"><output>${show(value)}</output></label>`;
}
const COLORS = T.colors, PARTS = T.parts, ROLE = T.roles;
function currentColor(key) {
  const p = state.raw.palette || {};
  if (p[key]) return hex7(p[key]);
  const c = spec?.[key === 'face' ? 'faceColor' : key];
  if (!c) return '#000000';
  return '#' + [c.r, c.g, c.b].map(v => Math.round(v).toString(16).padStart(2, '0')).join('');
}
// Re-rendering the controls keeps the folded sections as they were and the scroll where it was.
function renderTune() {
  const box = $('tunebox');
  const open = [...box.querySelectorAll('details[open]')].map(d => d.dataset.d), scroll = $('tune').scrollTop;
  requestAnimationFrame(() => {
    for (const d of box.querySelectorAll('details')) if (open.includes(d.dataset.d)) d.open = true;
    $('tune').scrollTop = scroll;
  });
  if (!editing || !state.raw) return;
  if (focus === 'cat' || !state.outfit[focus]) {
    focus = 'cat';
    const long = state.raw.body === 'longhair';
    const earOptions = long ? ['plain', 'folded', 'tufted'] : ['plain', 'folded'];
    const ears = earOptions.includes(state.raw.ears) ? state.raw.ears : 'plain';
    // A shorthair's ears are part of its head, drawn in the coat colour; only a longhair has ear and face colours.
    const main = long ? ['coat', 'face', 'ear', 'tail', 'iris'] : ['coat', 'tail', 'iris'];
    const more = long ? ['ruff', 'pupil', 'eyelid', 'outline', 'faceOutline', 'ruffEdge', 'whisker', 'mouth'] : ['pupil', 'eyelid', 'outline', 'whisker', 'mouth'];
    // Listed head to tail and numbered within each part; the file keeps its own order, which sets what lies on top.
    const where = m => m.space === 'ear' ? 'ear' : m.part;
    const marks = (state.raw.marks || []).map((m, i) => [m, i]).filter(([m]) => fits(m))
      .sort(([a, i], [b, j]) => HEAD_TO_TAIL.indexOf(where(a)) - HEAD_TO_TAIL.indexOf(where(b)) || i - j);
    const nth = marks.map(([m], k) => marks.slice(0, k + 1).filter(([n]) => where(n) === where(m)).length);
    // Shorthair tail stripes are kept apart from the marks; they share one colour here, as every built-in cat has.
    const bands = !long && state.raw.tailBands?.length ? state.raw.tailBands : null;
    const markRow = (swatchAttrs, color, label, key) => {
      const off = state.hidden.includes(key);
      return `<div class="mark${off ? ' off' : ''}">${swatch('', color, swatchAttrs)}<span>${esc(label)}</span><button type="button" class="icon" data-t="${key}" aria-label="${off ? T.show : T.hide}: ${esc(label)}">${off
          ? '<svg viewBox="0 0 24 24"><path d="M3 3l18 18M10.6 6.2A9.8 9.8 0 0 1 12 6c5 0 9 6 9 6a15 15 0 0 1-2.7 3.2M6.4 7.6C4.2 9.1 3 12 3 12s4 6 9 6a8.6 8.6 0 0 0 3.3-.7"/></svg>'
          : '<svg viewBox="0 0 24 24"><path d="M3 12s4-6 9-6 9 6 9 6-4 6-9 6-9-6-9-6z"/><circle cx="12" cy="12" r="2.6"/></svg>'}</button></div>`;
    };
    box.innerHTML = `<div class="fields">
        <input class="itemname" data-cat="name" value="${esc(state.raw.name || '')}" maxlength="40" aria-label="${esc(T.catName)}">
        <label class="field"><span>${T.catBy}</span><input data-cat="author" value="${esc(state.raw.author || '')}" placeholder="${esc(T.anon)}" maxlength="40"></label>
        <label class="field"><span>${T.catLine}</span><input data-cat="desc" value="${esc(state.desc || '')}" maxlength="80"></label>
        <label class="field"><span>${T.catTags}</span><input data-cat="tags" value="${esc(state.tags || '')}" placeholder="${esc(T.tagsHint)}" maxlength="80"></label>
      </div>
      <div class="sec"><div class="seg" id="body" role="group" aria-label="${T.fur}"><button type="button" data-b="shorthair" aria-pressed="${!long}">${T.short}</button><button type="button" data-b="longhair" aria-pressed="${long}">${T.long}</button></div></div>
      <div class="sec"><div class="seg" role="group" aria-label="${T.earShape}">${earOptions.map(value =>
        `<button type="button" data-ears="${value}" aria-pressed="${value === ears}">${T.ears[value]}</button>`).join('')}</div></div>
      <div class="sec"><div class="swatches">${main.map(k => swatch(COLORS[k], currentColor(k), `data-k="${k}"`)).join('')}</div></div>
      <details class="sec" data-d="colors"><summary>${T.moreColors}</summary><div class="swatches">${more.map(k => swatch(COLORS[k], currentColor(k), `data-k="${k}"`)).join('')}</div></details>
      <details class="sec" data-d="marks"${marks.length || bands ? '' : ' hidden'}><summary>${T.marks(marks.length + (bands ? 1 : 0))}</summary><div class="marks">${
        marks.map(([m, i], k) => markRow(`data-m="${i}" aria-label="${T.mark(i + 1)}"`, m.color, `${PARTS[where(m)] || m.part} · ${nth[k]}`, i)).join('')}${
        bands ? markRow(`data-bands aria-label="${esc(T.bands)}"`, bands[0].color, T.bands, 'bands') : ''}</div></details>
      <div class="acts"><button type="button" class="pill ghost" data-copycat>${T.copyBare}</button><button type="button" class="pill ghost" data-savecat>${T.saveBare}</button></div>`;
    return;
  }
  const key = focus, item = itemOf(state.outfit[key]), slot = item.slot, tune = tuneOf(key), a = aboutOf(key);
  const colors = {...item.roles, ...(tune.colors || {})};
  box.innerHTML = `<div class="fields">
      <input class="itemname" data-about="name" value="${esc(a.name)}" maxlength="40" aria-label="${esc(T.itemName)}">
      <label class="field"><span>${T.catBy}</span><input data-about="author" value="${esc(a.author)}" placeholder="${esc(T.anon)}" maxlength="40"></label>
      <label class="field"><span>${T.catLine}</span><input data-about="line" value="${esc(a.line)}" maxlength="80"></label>
      <label class="field"><span>${T.catTags}</span><input data-about="tags" value="${esc(a.tags)}" placeholder="${esc(T.tagsHint)}" maxlength="80"></label>
    </div>
    <div class="swatches">${Object.entries(colors).map(([role, c]) => swatch(ROLE[role] || role, c, `data-s="${key}" data-r="${esc(role)}"`)).join('')}</div>
    ${slot === 'head' ? `<div class="seg" role="group" aria-label="${T.hatShape}"><button type="button" data-s="${key}" data-flat="" aria-pressed="${!tune.flat}">${T.rounded}</button><button type="button" data-s="${key}" data-flat="1" aria-pressed="${!!tune.flat}">${T.flat}</button></div>` : ''}
    ${slot === 'neck' ? `<div class="seg" role="group"><button type="button" data-s="${key}" data-tk="" aria-pressed="${!tune.tucked}">${T.chinFront}</button><button type="button" data-s="${key}" data-tk="1" aria-pressed="${!!tune.tucked}">${T.chinBehind}</button></div>` : ''}
    ${slot === 'tail' ? slider(T.along, 'at', tune.at ?? item.at, 6, 22, 1, '', key) : ''}
    ${slider(T.size, 'size', tune.size ?? 1, ...RANGES.size, .01, '%', key)}
    ${slot !== 'tail' ? slider(T.across, 'dx', tune.dx ?? 0, ...RANGES.dx, .5, '', key) + slider(T.updown, 'dy', tune.dy ?? 0, ...RANGES.dy, .5, '', key) : ''}
    ${item.tilt ? slider(T.tilt, 'tilt', tune.tilt ?? 0, ...RANGES.tilt, 1, '°', key) : ''}
    <p class="hint2">${T.dragHint}</p>
    <div class="acts"><button type="button" class="pill ghost" data-copyitem="${key}">${T.copyItem}</button><button type="button" class="pill ghost" data-saveitem="${key}">${T.saveItem}</button><button type="button" class="pill ghost" data-off="${key}">${T.takeOff}</button></div>`;
}
$('tunebox').addEventListener('focusin', e => {
  if (e.target.matches('input[data-k="mouth"]:not([data-s])') && poseMode !== 'hunt') document.querySelector('#poses [data-p="hunt"]').click();
});
$('tunebox').addEventListener('click', e => {
  const t = e.target;
  const body = t.closest('[data-b]');
  if (body) { state.raw.body = body.dataset.b; refresh(); return; }
  const ears = t.closest('[data-ears]');
  if (ears) {
    if (ears.dataset.ears === 'plain') delete state.raw.ears;
    else state.raw.ears = ears.dataset.ears;
    refresh();
    $('tunebox').querySelector(`[data-ears="${ears.dataset.ears}"]`).focus({preventScroll: true});
    return;
  }
  const eye = t.closest('[data-t]');
  if (eye) { const i = eye.dataset.t === 'bands' ? 'bands' : +eye.dataset.t; state.hidden = state.hidden.includes(i) ? state.hidden.filter(x => x !== i) : [...state.hidden, i]; refresh(); return; }
  const flat = t.closest('[data-flat]'), hat = flat && tuneOf(+flat.dataset.s);
  if (hat) { if (flat.dataset.flat) hat.flat = true; else delete hat.flat; refresh(); return; }
  const tk = t.closest('[data-tk]'), neck = tk && tuneOf(+tk.dataset.s);
  if (neck) { if (tk.dataset.tk) neck.tucked = true; else delete neck.tucked; refresh(); return; }
  const off = t.closest('[data-off]');
  if (off) { takeOff(+off.dataset.off); refresh(); return; }
  if (t.closest('[data-copycat]')) { navigator.clipboard.writeText(bareText()).then(() => { markKept(); toast(T.copied); count('cat', state.cat, 'copy'); }, () => toast(T.noCopy)); return; }
  if (t.closest('[data-savecat]')) { download(bareText(), `${slug(state.raw.name)}.meltycat`); count('cat', state.cat, 'download'); return; }
  const copy = t.closest('[data-copyitem]');
  if (copy) { const n = +copy.dataset.copyitem; navigator.clipboard.writeText(bakedText(n)).then(() => { markKept(); toast(T.itemCopied); count('item', originOf(itemOf(state.outfit[n])), 'copy'); }, () => toast(T.noCopy)); return; }
  const save = t.closest('[data-saveitem]');
  if (save) { const n = +save.dataset.saveitem; download(bakedText(n), `${slug(aboutOf(n).name)}.json`); count('item', originOf(itemOf(state.outfit[n])), 'download'); }
});
// Asks first, in the page's own little window; `alt`, a label and what it does, comes first when given.
function ask(text, yes, then, alt) {
  $('askText').textContent = text;
  $('askYes').textContent = yes;
  $('askYes').className = alt ? 'pill ghost' : 'pill';
  $('askYes').onclick = () => { $('ask').close(); then(); };
  $('askAlt').hidden = !alt;
  if (alt) { $('askAlt').textContent = alt[0]; $('askAlt').onclick = () => { $('ask').close(); alt[1](); }; }
  $('ask').showModal();
}
// Something brought in while editing replaces what's being edited, so it asks first if that isn't taken home.
const guard = then => unsaved() ? ask(T.askExit, T.exitAnyway, then, takeHomeThen(then)) : then();
$('tunebox').addEventListener('input', e => {
  const t = e.target;
  // A worn accessory's name, maker and line: the name goes into its file, all three into the share form.
  if (t.dataset.about && typeof focus === 'number' && state.outfit[focus]) {
    const w = state.outfit[focus];
    w.about = {...aboutOf(focus), [t.dataset.about]: t.dataset.about === 'tags' ? t.value : t.value.trim()};
    rebuild(); renderWorn();
    return;
  }
  // The cat's name, maker and line.
  if (t.dataset.cat) {
    const v = t.value.trim();
    if (t.dataset.cat === 'name') { state.raw.name = v || T.myCat; $('name').value = v; }
    else if (t.dataset.cat === 'author') { if (v) state.raw.author = v; else delete state.raw.author; }
    else if (t.dataset.cat === 'tags') state.tags = t.value;
    else state.desc = v;
    rebuild(); renderWorn(); renderDesc(); syncButtons();
    return;
  }
  if (t.dataset.k && !t.dataset.s) {
    const was = state.raw.palette?.[t.dataset.k] || '', alpha = was.length === 9 ? was.slice(7) : '';
    state.raw.palette = {...state.raw.palette, [t.dataset.k]: t.value.toUpperCase() + alpha};
    t.previousElementSibling.style.background = t.value;
  } else if (t.dataset.bands !== undefined) {
    for (const b of state.raw.tailBands) b.color = t.value.toUpperCase() + (b.color.length === 9 ? b.color.slice(7) : '');
    t.previousElementSibling.style.background = t.value;
  } else if (t.dataset.m !== undefined) {
    const m = state.raw.marks[+t.dataset.m], alpha = m.color.length === 9 ? m.color.slice(7) : '';
    m.color = t.value.toUpperCase() + alpha;
    t.previousElementSibling.style.background = t.value;
  } else if (t.dataset.s && tuneOf(+t.dataset.s)) {
    const slot = +t.dataset.s, tune = tuneOf(slot);
    if (t.dataset.r) {
      const role = t.dataset.r, item = itemOf(state.outfit[slot]);
      const alpha = (item.roles[role] || '').length === 9 ? item.roles[role].slice(7) : '';
      tune.colors = {...tune.colors, [role]: t.value.toUpperCase() + alpha};
      t.previousElementSibling.style.background = t.value;
    } else if (t.dataset.k) {
      const k = t.dataset.k, v = +t.value;
      tune[k] = v;
      t.nextElementSibling.textContent = k === 'size' ? Math.round(v * 100) + '%' : k === 'tilt' ? Math.round(v) + '°' : k === 'at' ? v : (v > 0 ? '+' : '') + v.toFixed(1);
    }
  } else return;
  rebuild();
});
// Renaming on the stage's window renames the cat being edited.
$('name').addEventListener('input', e => {
  if (!editing) return;
  state.raw.name = e.target.value.trim() || T.myCat;
  const field = document.querySelector('#tunebox [data-cat="name"]'); if (field) field.value = e.target.value;
  rebuild(); renderWorn(); syncButtons();
});

// Browsing has two tabs; editing hides them and shows the controls instead.
function startUndo() { clearTimeout(snapTimer); undoStack.length = 0; lastSnap = snap(); syncUndo(); }
// On the accessories, the stage shows the chosen one on a see-through stand-in cat.
const standIn = () => !editing && tab === 'items' && !!pick;
let ghost = null;
function standInSpecs() {
  ghost = null;
  const item = find(pick);
  if (item) {
    try {
      const worn = dressed([{item: item.id}]);
      // On the stage the stand-in has eyes, faint like the rest of it, so it reads as awake, asleep or blinking.
      ghost = {cat: MeltyCat.parseSkin(JSON.stringify({...GHOST, palette: {...GHOST.palette, iris: '#D6CABB', pupil: '#1D1B2E'}, accessories: worn})),
        // The renderer draws a closed eye's line fully opaque in the lid and iris colours, so on the clear layer they
        // can't be clear: a grey like the faded pupils, with the iris itself still unseen.
        item: MeltyCat.parseSkin(JSON.stringify({...GHOST, palette: {...CLEAR_PALETTE, eyelid: '#9A959A', iris: '#9A959A00'}, accessories: worn}))};
    } catch (e) {}
  }
  drawn = '';
}
function showMode() {
  if (tab === 'items' && !pick) pick = LIB.find(i => !i.imported)?.id || null;
  standInSpecs();
  // Nodding keeps the head moving, so it waits until editing is done.
  const nod = document.querySelector('#poses [data-p="nod"]');
  nod.disabled = holding();
  nod.title = holding() ? T.nodLater : '';
  if (holding() && poseMode === 'nod') document.querySelector('#poses [data-p="live"]').click();
  $('previewBtn').hidden = !editing;
  $('previewBtn').setAttribute('aria-pressed', previewing);
  $('previewBar').hidden = !previewing;
  for (const id of ['worn', 'tunebox']) { $(id).inert = previewing; $(id).classList.toggle('dim', previewing); }
  $('importBtn').disabled = previewing;
  syncUndo();
  $('tabs').hidden = editing;
  $('editHint').hidden = !editing;
  for (const t of document.querySelectorAll('.tab')) {
    const on = t.getAttribute('aria-controls') === tab;
    t.setAttribute('aria-selected', on);
    t.tabIndex = on ? 0 : -1;
  }
  $('cats').hidden = editing || tab !== 'cats';
  $('items').hidden = editing || tab !== 'items';
  $('tune').hidden = !editing;
  for (const b of document.querySelectorAll('.undo')) b.hidden = !editing;
  $('makeBtn').hidden = $('shareFile').hidden = editing;
  $('shareBtn').hidden = !editing;
  $('take').hidden = editing;
  $('download').querySelector('span').textContent = standIn() ? T.saveItem : T.takeHome;
  $('finish').hidden = !editing;
  if (!editing && tab === 'cats') renderCats();
  renderItems();
  refresh();
}
for (const t of document.querySelectorAll('.tab')) t.addEventListener('click', () => { tab = t.getAttribute('aria-controls'); showMode(); });
const setPreview = on => { previewing = on; showMode(); };
$('previewBtn').addEventListener('click', () => setPreview(!previewing));
$('endPreview').addEventListener('click', () => setPreview(false));
// Editing ends in the bench's own footer, where the eye already is.
document.querySelector('[data-takehome]').addEventListener('click', () => $('download').click());
document.querySelector('[data-copyhome]').addEventListener('click', () => $('copy').click());

// Take it home. Each cat or accessory taken, downloaded or copied, adds one to its count (/api/hit): a remix counts for
// the cat it started from, a worn accessory for the one it came from. A cat from a file or an AI has none.
const originOf = i => i ? (i.imported ? i.from : i.id) : null;
function count(kind, id, how) {
  if (id) fetch('/api/hit', {method: 'POST', body: JSON.stringify({kind, id, how}), keepalive: true}).catch(() => {});
}
const slug = (s, or = 'cat') => String(s || or).trim().toLowerCase().replace(/[^\p{L}\p{N}]+/gu, '-').replace(/^-|-$/g, '') || or;
function download(text, file) {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob([text], {type: 'application/json'}));
  a.download = file;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  markKept();
  toast(T.saved(file));
}
// Browsing the accessories, the same buttons give the chosen accessory as it is, the way a worn one is given while editing.
const pickedText = () => { const i = find(pick); return JSON.stringify(Wardrobe.bake(i, {}, i.imported ? i.from : i.id), null, 1); };
$('download').addEventListener('click', () => {
  if (standIn()) { download(pickedText(), `${slug(name(find(pick).name), 'accessory')}.json`); count('item', originOf(find(pick)), 'download'); }
  else { download(JSON.stringify(output(), null, 1), `${slug(state.raw.name)}.meltycat`); count('cat', state.cat, 'download'); }
});
$('copy').addEventListener('click', async () => {
  const item = standIn();
  try {
    await navigator.clipboard.writeText(item ? pickedText() : JSON.stringify(output(), null, 1));
    if (!item) markKept();
    toast(item ? T.itemCopied : T.copied);
    if (item) count('item', originOf(find(pick)), 'copy'); else count('cat', state.cat, 'copy');
  } catch (e) { toast(T.noCopy); }
});
$('needs').textContent = T.needs;
const HOW_TITLE = $('howTitle').textContent;
$('how').addEventListener('click', () => {
  $('howTitle').textContent = standIn() ? T.itemHow : HOW_TITLE;
  $('steps').innerHTML = (standIn() ? T.itemSteps : T.steps).map(s => `<li>${s}</li>`).join('');
  $('howto').showModal();
});
$('close').addEventListener('click', () => $('howto').close());
$('openFile').addEventListener('click', () => $('file').click());
$('importBtn').addEventListener('click', () => $('file').click());

// Drawing a new cat with AI, and sharing one: two dialogs that do the copying for you.
const GUIDE = 'https://raw.githubusercontent.com/viztopia/meltycat/main/skins/AI-GUIDE.md';
// The same text as the app's Copy AI Guide: the guide with two templates appended.
async function guideText() {
  let text = await fetch(GUIDE).then(r => { if (!r.ok) throw new Error(r.status); return r.text(); });
  for (const [title, file] of [['shorthair template (li-hua)', 'li-hua'], ['longhair template (ragdoll)', 'ragdoll']]) {
    text += `\n\n## Appendix: ${title}\n\n\`\`\`json\n${await fetch(`/skins/${file}.meltycat`).then(r => r.text())}\`\`\`\n`;
  }
  return text;
}
const catText = () => JSON.stringify(output(), null, 1);
// The cat alone: nothing from the wardrobe on it.
const bareText = () => JSON.stringify(output(true, {...state, outfit: []}), null, 1);
// A worn thing as an accessory of its own, as it looks on the cat now. One from the gallery or the built-in wardrobe
// notes its id as `from`; one brought in keeps the `from` it came with.
function baked(n) {
  const w = state.outfit[n], i = itemOf(w), out = Wardrobe.bake(i, w, i.imported ? i.from : i.id);
  if (w.about?.name) out.name = w.about.name;
  return out;
}
const bakedText = n => JSON.stringify(baked(n), null, 1);
async function itemGuideText() {
  let text = await fetch('/skins/accessory-guide.md').then(r => { if (!r.ok) throw new Error(r.status); return r.text(); });
  for (const id of ['santa', 'bell-collar']) {
    const json = Wardrobe.bake(Wardrobe.ITEMS.find(x => x.id === id), {});
    json.name = json.name.en;
    text += `\n\n## Example: ${json.name}\n\n\`\`\`json\n${JSON.stringify(json, null, 1)}\n\`\`\`\n`;
  }
  return text;
}
const shared = () => +$('wornSel').value;
const itemAbout = () => aboutOf(shared());
const COPY = {guide: guideText, cat: async () => catText(),
  prompt: async () => T.submitPrompt({what: 'cat', name: state.raw.name || T.myCat, line: state.desc, tags: splitTags(state.tags).join(', '), data: catText()}),
  itemGuide: itemGuideText, item: async () => bakedText(shared()),
  itemPrompt: async () => T.submitPrompt({what: 'item', ...itemAbout(), data: bakedText(shared())}),
  fileCatPrompt: async () => T.submitPrompt({what: 'cat'}), fileItemPrompt: async () => T.submitPrompt({what: 'item'})};
// Copying the cat or one of its accessories to share counts as taking it home.
const KEEPS = ['cat', 'prompt', 'item', 'itemPrompt'];
// A new or removed item changes its slot's card frame, so that slot's pictures are drawn again.
function forgetFrames(slot) { delete slotFrames[slot]; for (const i of LIB) if (i.slot === slot) delete pics[i.id]; }
// The make dialog has two ways (with AI, by hand) and each does a cat or an accessory; the share dialog only the latter.
function dialogTab(dialog, which, mode) {
  if (which) dialog.dataset.sub = which;
  if (mode) dialog.dataset.mode = mode;
  const sub = dialog.dataset.sub || 'cat', way = dialog.dataset.mode || 'ai';
  for (const b of dialog.querySelectorAll('[data-mode]')) b.setAttribute('aria-selected', b.dataset.mode === way);
  for (const b of dialog.querySelectorAll('[data-dt]')) b.setAttribute('aria-selected', b.dataset.dt === sub);
  // Sharing while browsing is for a file you already have; while editing, for what's being edited.
  const panel = (dialog.querySelector('[data-mode]') && way === 'hand' ? 'hand-' : dialog.id === 'share' && !editing ? 'file-' : '') + sub;
  for (const p of dialog.querySelectorAll('[data-dp]')) p.hidden = p.dataset.dp !== panel;
  if (dialog.id === 'share' && editing && sub === 'item') renderWornSel();
}
for (const d of [$('make'), $('share')]) d.querySelector('.dtabs').addEventListener('click', e => { const b = e.target.closest('[data-dt]'); if (b) dialogTab(d, b.dataset.dt); });
$('make').querySelector('.dmodes').addEventListener('click', e => { const b = e.target.closest('[data-mode]'); if (b) dialogTab($('make'), null, b.dataset.mode); });
$('share').querySelector('[data-goto]').addEventListener('click', () => { $('share').close(); openGuide('make', 'item', 'ai'); });
// The share dialog offers what the cat wears, the one being tuned first.
function renderWornSel() {
  const sel = $('wornSel'), n = state.outfit.length;
  $('noWorn').hidden = n > 0;
  $('hasWorn').hidden = !n;
  if (!n) return;
  const at = typeof focus === 'number' && focus < n ? focus : +sel.value < n ? +sel.value : n - 1;
  sel.innerHTML = state.outfit.map((w, k) => `<option value="${k}"${k === at ? ' selected' : ''}>${esc(aboutOf(k).name)}</option>`).join('');
  sel.closest('.which').hidden = n < 2;
  syncItemForm();
}
function syncItemForm() {
  const a = aboutOf(shared()), q = encodeURIComponent;
  $('itemFormLink').href = `https://github.com/viztopia/meltycat-cattery/issues/new?template=submit-accessory.yml&title=${q('Accessory: ' + a.name)}&name=${q(a.name)}${a.author ? `&author=${q(a.author)}` : ''}${a.line ? `&line=${q(a.line)}` : ''}${splitTags(a.tags).length ? `&tags=${q(splitTags(a.tags).join(', '))}` : ''}`;
}
$('wornSel').addEventListener('change', syncItemForm);
for (const b of document.querySelectorAll('[data-copy]')) b.addEventListener('click', async () => {
  try { await navigator.clipboard.writeText(await COPY[b.dataset.copy]()); if (KEEPS.includes(b.dataset.copy)) markKept(); toast(T.copiedWhat[b.dataset.copy]); } catch (e) { toast(T.noCopy); }
});
function openGuide(id, tab, mode) {
  if (tab || mode || id === 'share') dialogTab($(id), tab, mode);
  if (id === 'share') {
    const n = state.raw?.name || '';
    const line = state.desc || '';
    $('formLink').href = `https://github.com/viztopia/meltycat-cattery/issues/new?template=submit-cat.yml&title=${encodeURIComponent('Cat: ' + n)}&name=${encodeURIComponent(n)}${line ? `&line=${encodeURIComponent(line)}` : ''}${splitTags(state.tags).length ? `&tags=${encodeURIComponent(splitTags(state.tags).join(', '))}` : ''}`;
  }
  if (!$(id).open) $(id).showModal();
  // Opening puts focus on the first tab; it goes to the chosen one instead, without a ring until the keyboard is used.
  $(id).querySelector('[data-dt][aria-selected=true]').focus({focusVisible: false});
}
$('makeBtn').addEventListener('click', () => openGuide('make'));
$('shareBtn').addEventListener('click', () => openGuide('share'));
$('shareFile').addEventListener('click', () => openGuide('share'));
for (const b of document.querySelectorAll('[data-openfile]')) b.addEventListener('click', () => { $('share').close(); $('file').click(); });
for (const b of document.querySelectorAll('[data-close]')) b.addEventListener('click', () => b.closest('dialog').close());
// An AI's reply usually wraps the skin in words or a code block: take from its first { to its last }.
$('useReply').addEventListener('click', () => {
  const t = $('reply').value, a = t.indexOf('{'), z = t.lastIndexOf('}');
  if (a < 0 || z < a) { toast(T.noSkinInReply); return; }
  guard(() => { if (openText(t.slice(a, z + 1), true)) { $('make').close(); $('reply').value = ''; toast(T.replyOn); } });
});
// An accessory, from an AI or a file, goes on the cat being edited, or starts editing the chosen cat, once the site can
// draw it on a cat and there's room. From an AI's reply it exists nowhere else yet.
function addItem(raw, fresh = false) {
  let item;
  try {
    item = Wardrobe.checkItem(raw);
    MeltyCat.parseSkin(JSON.stringify({...GHOST, accessories: Wardrobe.dress([{item: '?'}], () => item)}));
  } catch (e) { toast(T.badItem(e.message)); return false; }
  const {name: given, ...body} = item;
  const added = {...body, id: 'my-' + Date.now().toString(36), name: given || T.myItem, imported: true};
  LIB.unshift(added);
  const no = wear(added);
  if (no) { LIB.shift(); toast(no); return false; }
  forgetFrames(added.slot);
  if (!editing) startEdit(state.outfit.length - 1, fresh);
  else { if (fresh) kept = null; refresh(); }
  toast(T.itemOn(name(added.name)));
  return true;
}
const isItem = o => o && typeof o === 'object' && !Array.isArray(o) && 'slot' in o && 'shapes' in o && !('palette' in o);
$('useItem').addEventListener('click', () => {
  const t = $('itemReply').value, a = t.indexOf('{'), z = t.lastIndexOf('}');
  if (a < 0 || z < a) { toast(T.noItemInReply); return; }
  let raw;
  try { raw = JSON.parse(t.slice(a, z + 1)); } catch (e) { toast(T.badItem(e.message)); return; }
  if (addItem(raw, true)) { $('make').close(); $('itemReply').value = ''; }
});
// Sharing by form from a file not opened here: the page reads the file and checks it is the kind asked for, then a
// button copies its text. Copying waits for that click: browsers don't reliably copy once the file picker took one.
let pickKind = null, pickText = null;
for (const b of document.querySelectorAll('[data-pick]')) b.addEventListener('click', () => { pickKind = b.dataset.pick; $('pickFile').click(); });
for (const b of document.querySelectorAll('[data-pickcopy]')) b.addEventListener('click', () => {
  navigator.clipboard.writeText(pickText).then(() => toast(T.picked[b.dataset.pickcopy]), () => toast(T.noCopy));
});
$('pickFile').addEventListener('change', async e => {
  const f = e.target.files[0], b = document.querySelector(`[data-pickcopy="${pickKind}"]`);
  e.target.value = ''; b.hidden = true;
  if (!f) return;
  const text = await f.text();
  let raw;
  try { raw = JSON.parse(text); } catch (e) { toast(T.notFile + e.message); return; }
  if (isItem(raw) !== (pickKind === 'item')) { toast(T.wrongKind[pickKind]); return; }
  try { if (pickKind === 'item') Wardrobe.checkItem(raw); else MeltyCat.parseSkin(text); }
  catch (e) { toast((pickKind === 'item' ? T.badItem : m => T.notSkin + m)(e.message)); return; }
  pickText = text;
  b.textContent = T.copyNow(raw.name ? name(raw.name) : f.name);
  b.hidden = false;
});

// Import, or a file dropped anywhere: a cat or an accessory, told apart by what's in it.
async function openFile(f) {
  const text = await f.text();
  let raw;
  try { raw = JSON.parse(text); } catch (e) { toast(T.notFile + e.message); return; }
  if (isItem(raw)) { if (addItem(raw)) $('make').close(); }
  else guard(() => { if (openText(text)) $('make').close(); });
}
$('file').addEventListener('change', e => { const f = e.target.files[0]; if (f) openFile(f); e.target.value = ''; });
addEventListener('dragover', e => e.preventDefault());
addEventListener('drop', e => { e.preventDefault(); const f = e.dataTransfer.files[0]; if (f) openFile(f); });

// The stage.
const HEADROOM = 24, PAD = 30, FW = 224;
const canvas = $('cat'), ctx = canvas.getContext('2d');
const anim = new MeltyCat.Animation(), groove = new MeltyCat.Groove();
let k = 1, drawn = '', mouse = null, lastInput = null, poseMode = 'live', look = null, nextBeat = 0, lastPose = null, first = true;
const POSES = T.poses;
const LOOKS = T.looks;
$('poses').innerHTML = POSES.map(([p, l]) => `<button type="button" class="chip" data-p="${p}" aria-pressed="${p === 'live'}">${l}</button>`).join('')
  + '<span class="sep"></span>' + LOOKS.map(([p, l]) => `<button type="button" class="chip" data-l="${p}" aria-pressed="false">${l}</button>`).join('');
$('poses').addEventListener('click', e => {
  const b = e.target.closest('.chip');
  if (!b) return;
  if (b.dataset.l) {
    look = look === b.dataset.l ? null : b.dataset.l;
    if (look) poseMode = 'live';
  } else { poseMode = b.dataset.p; look = null; }
  document.querySelectorAll('#poses .chip').forEach(c => c.setAttribute('aria-pressed', c.dataset.l ? c.dataset.l === look : c.dataset.p === poseMode && !look));
  anim.releaseGuest();
  anim.lastActivity = performance.now() / 1000;
});
function size() {
  const r = canvas.getBoundingClientRect();
  k = r.width / FW;
  canvas.width = Math.round(r.width * devicePixelRatio);
  canvas.height = Math.round(r.height * devicePixelRatio);
  drawn = '';
}
const local = p => { const r = canvas.getBoundingClientRect(); return {x: (p.x - r.left) / k, y: (p.y - r.top) / k - PAD}; };
addEventListener('pointermove', e => { mouse = {x: e.clientX, y: e.clientY}; if (!look) lastInput = performance.now() / 1000; }, {passive: true});
addEventListener('resize', size);
// The cat on the stage, or on the accessories the stand-in: the sketch at 45%, like the cards, and the accessory solid.
const shown = () => standIn() ? ghost?.cat : spec;
const sketch = document.createElement('canvas');
function render(p) {
  if (!shown()) return;
  const key = JSON.stringify(p) + canvas.width;
  if (key === drawn) return;
  drawn = key;
  ctx.setTransform(1, 0, 0, 1, 0, 0);
  ctx.clearRect(0, 0, canvas.width, canvas.height);
  const u = k * devicePixelRatio;
  ctx.setTransform(u, 0, 0, u, 0, PAD * u);
  if (standIn()) {
    // Drawn whole, then faded as one, so the parts behind stay behind instead of showing through.
    const g = sketch.getContext('2d');
    if (sketch.width !== canvas.width || sketch.height !== canvas.height) { sketch.width = canvas.width; sketch.height = canvas.height; }
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.clearRect(0, 0, sketch.width, sketch.height);
    g.setTransform(u, 0, 0, u, 0, PAD * u);
    MeltyCat.draw(g, p, ghost.cat, HEADROOM);
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.globalAlpha = .45; ctx.drawImage(sketch, 0, 0); ctx.globalAlpha = 1;
    ctx.setTransform(u, 0, 0, u, 0, PAD * u);
    MeltyCat.draw(ctx, p, ghost.item, HEADROOM);
  } else MeltyCat.draw(ctx, p, spec, HEADROOM);
}
// Dragging a worn thing on the stage. Which one is under the pointer: the cat drawn again, unseen, in the same pose,
// with everything but its accessories clear and each worn thing in a colour that names it.
const CLEAR = '#00000000';
function hitImage() {
  const keys = state.outfit.map((_, n) => n);
  if (!keys.length || !lastPose) return null;
  try {
    const raw = JSON.parse(JSON.stringify(state.raw));
    raw.palette = Object.fromEntries(['coat', 'face', 'ear', 'tail', 'ruff', 'iris', 'pupil', 'eyelid', 'outline', 'whisker', 'mouth', 'crease', 'faceOutline', 'ruffEdge'].map(c => [c, CLEAR]));
    raw.marks = []; delete raw.tailBands; raw.eyeShine = 0;
    raw.accessories = dressed(state.outfit).map(a => ({...a, color: '#' + (24 + 28 * a.outfit).toString(16).padStart(2, '0') + '00FF'}));
    const hit = document.createElement('canvas');
    hit.width = canvas.width; hit.height = canvas.height;
    const g = hit.getContext('2d', {willReadFrequently: true}), u = k * devicePixelRatio;
    g.setTransform(u, 0, 0, u, 0, PAD * u);
    MeltyCat.draw(g, lastPose, MeltyCat.parseSkin(JSON.stringify(raw)), HEADROOM);
    return {keys, w: hit.width, h: hit.height, data: g.getImageData(0, 0, hit.width, hit.height).data};
  } catch (e) { return null; }
}
const keyAt = (img, n) => img.data[n + 3] < 100 || img.data[n + 1] > 30 || img.data[n + 2] < 200 ? null : img.keys[Math.round((img.data[n] - 24) / 28)] ?? null;
function hitKey(p) {
  const img = hitImage();
  if (!img) return null;
  const r = canvas.getBoundingClientRect(), x = Math.round((p.x - r.left) * devicePixelRatio), y = Math.round((p.y - r.top) * devicePixelRatio);
  if (x < 0 || y < 0 || x >= img.w || y >= img.h) return null;
  return keyAt(img, (y * img.w + x) * 4);
}
// The focused thing's box on the stage, in CSS pixels from the canvas's corner.
function boxOf(key) {
  const img = hitImage();
  if (!img) return null;
  let x0 = img.w, y0 = img.h, x1 = -1, y1 = -1;
  for (let y = 0; y < img.h; y += 2) for (let x = 0; x < img.w; x += 2) {
    if (keyAt(img, (y * img.w + x) * 4) === key) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
  }
  if (x1 < 0) return null;
  const d = devicePixelRatio;
  return {x: x0 / d, y: y0 / d, w: (x1 - x0) / d, h: (y1 - y0) / d};
}
let drag = null, boxAt = 0;
const TUNE_SWING = new URLSearchParams(location.search).has('swing') ? +new URLSearchParams(location.search).get('swing') : .35;
const clampTo = (v, [lo, hi]) => Math.min(hi, Math.max(lo, v));
const SHOW = {size: v => Math.round(v * 100) + '%', tilt: v => Math.round(v) + '°', at: v => v, dx: v => (v > 0 ? '+' : '') + (+v).toFixed(1), dy: v => (v > 0 ? '+' : '') + (+v).toFixed(1)};
function syncSliders(key) {
  const w = tuneOf(key) || {};
  for (const k of Object.keys(SHOW)) {
    const input = document.querySelector(`#tunebox input[data-s="${key}"][data-k="${k}"]`);
    if (input && w[k] !== undefined) { input.value = w[k]; input.nextElementSibling.textContent = SHOW[k](w[k]); }
  }
}
function updateBox() {
  const el = $('box'), key = focus;
  const on = holding() && key !== 'cat' && !!tuneOf(key);
  if (!on) { el.hidden = true; return; }
  const b = boxOf(key);
  if (!b) { el.hidden = true; return; }
  const pad = 6;
  el.hidden = false;
  el.style.left = canvas.offsetLeft + b.x - pad + 'px';
  el.style.top = canvas.offsetTop + b.y - pad + 'px';
  el.style.width = b.w + 2 * pad + 'px';
  el.style.height = b.h + 2 * pad + 'px';
  const item = itemOf(state.outfit[key]);
  el.querySelector('.rot').hidden = !item.tilt;
  el.classList.toggle('tail', item.slot === 'tail');
}
function startDrag(e, key, mode) {
  const w = tuneOf(key), item = itemOf(state.outfit[key]);
  if (!w) return;
  e.preventDefault(); e.stopPropagation();
  e.target.setPointerCapture(e.pointerId);
  const r = $('box').getBoundingClientRect();
  const c = {x: r.left + r.width / 2, y: r.top + r.height / 2};
  drag = {key, mode, x: e.clientX, y: e.clientY, c, dx: w.dx ?? 0, dy: w.dy ?? 0, at: w.at ?? item.at ?? 16, size: w.size ?? 1, tilt: w.tilt ?? 0,
    d0: Math.max(8, Math.hypot(e.clientX - c.x, e.clientY - c.y)), a0: Math.atan2(e.clientY - c.y, e.clientX - c.x)};
  canvas.style.cursor = mode === 'move' ? 'grabbing' : '';
}
function moveDrag(e) {
  if (!drag) return false;
  const w = tuneOf(drag.key);
  if (!w) { drag = null; return true; }
  if (drag.mode === 'size') {
    w.size = Math.round(clampTo(drag.size * Math.hypot(e.clientX - drag.c.x, e.clientY - drag.c.y) / drag.d0, RANGES.size) * 100) / 100;
  } else if (drag.mode === 'rot') {
    const a = Math.atan2(e.clientY - drag.c.y, e.clientX - drag.c.x);
    w.tilt = Math.round(clampTo(drag.tilt + (a - drag.a0) * 180 / Math.PI, RANGES.tilt));
  } else {
    const mx = (e.clientX - drag.x) / k, my = (e.clientY - drag.y) / k;
    // A tail item slides along the tail, which hangs down: about four units a segment.
    if (itemOf(state.outfit[drag.key]).slot === 'tail') w.at = Math.round(clampTo(drag.at + my / 4, RANGES.at));
    else { w.dx = Math.round(clampTo(drag.dx + mx, RANGES.dx) * 2) / 2; w.dy = Math.round(clampTo(drag.dy + my, RANGES.dy) * 2) / 2; }
  }
  rebuild(); syncSliders(drag.key);
  return true;
}
const endDrag = () => { if (drag) { drag = null; canvas.style.cursor = ''; } };
canvas.addEventListener('pointerdown', e => {
  if (!holding()) return;
  const key = hitKey({x: e.clientX, y: e.clientY});
  if (key === null) return;
  focus = key;
  renderWorn(); renderTune();
  startDrag(e, key, 'move');
});
canvas.addEventListener('pointermove', e => {
  if (moveDrag(e)) return;
  const hit = holding() ? hitKey({x: e.clientX, y: e.clientY}) : null;
  canvas.style.cursor = hit !== null ? 'grab' : '';
});
canvas.addEventListener('pointerup', endDrag);
canvas.addEventListener('pointercancel', endDrag);
$('box').addEventListener('pointerdown', e => {
  const h = e.target.closest('[data-h]');
  if (h && focus !== 'cat') startDrag(e, focus, h.dataset.h);
});
$('box').addEventListener('pointermove', e => { moveDrag(e); });
$('box').addEventListener('pointerup', endDrag);
$('box').addEventListener('pointercancel', endDrag);

function tick(ms) {
  const now = ms / 1000;
  const r = canvas.getBoundingClientRect();
  let screen = mouse || {x: r.left + r.width * .2, y: r.top + r.height * .55};
  if (look) {
    screen = {left: {x: r.left - 520, y: r.top + r.height * .45}, front: {x: r.left + r.width * .42, y: r.top + r.height * .75},
      right: {x: r.right + 520, y: r.top + r.height * .45}}[look];
    lastInput = now;
  }
  // While editing, the cat holds still and looks ahead, so what you're placing stays put.
  if ((holding() && poseMode === 'live' && !look) || drag) { screen = {x: r.left + r.width * .42, y: r.top + r.height * .75}; lastInput = now; }
  const here = local(screen);
  let over = false;
  try { over = !!shown() && poseMode === 'live' && !look && !drag && !holding() && MeltyCat.hitsPettingArea(here, lastPose || MeltyCat.newPose(here), shown(), HEADROOM); } catch (e) {}
  anim.observe(now, screen, poseMode === 'live' ? lastInput : null, k, over);
  if (first || poseMode !== 'asleep' && poseMode !== 'live') anim.lastActivity = now;
  first = false;
  if (poseMode === 'asleep') anim.dozeForGuest(null);
  else if (poseMode === 'hunt') anim.attendGuest({x: -30, y: 40 + (holding() ? 0 : 10 * Math.sin(now * 2.2))}, 2);
  if (poseMode === 'nod' && now >= nextBeat) { groove.add([now]); nextBeat = now + .5; }
  anim.groove = groove.update(now, poseMode === 'nod' ? 'nod' : 'off');
  lastPose = anim.sample(now, here, 1, false);
  // While editing, the tail holds one gentle bend too, so nothing on the cat moves but what you move.
  if (holding()) {
    Object.assign(lastPose, {swing: TUNE_SWING, curl: 0, tailTwitch: 0, tailWave: 0, tailWavePhase: 0});
    if (poseMode === 'live') lastPose.tailMotion = 0;
    // The mouth colour shows only when the cat chatters; while it is being chosen, the hunting cat's mouth stands open.
    if (poseMode === 'hunt' && document.activeElement?.matches('#tunebox input[data-k="mouth"]:not([data-s])')) {
      Object.assign(lastPose, {chatter: 1, chatterAge: Math.PI / 102, chatterCode: ''});
    }
  }
  render(lastPose);
  if (holding() && ms - boxAt > 120) { boxAt = ms; updateBox(); } else if (!holding() && !$('box').hidden) $('box').hidden = true;
  requestAnimationFrame(tick);
}

const openFromHash = () => { if (state.raw && ['#make', '#share'].includes(location.hash)) openGuide(location.hash.slice(1)); };
addEventListener('hashchange', openFromHash);
(async () => {
  renderItemFilters(); renderCatFilters();
  [CATS] = await Promise.all([loadCats(), loadItems()]);
  await Promise.all(CATS.map(c => rawOf(c).then(raw => { c.body = raw.body; if (!c.name) c.name = raw.name; }).catch(() => {})));
  await chooseCat(CATS[0]);
  showMode();
  openFromHash();
  size();
  requestAnimationFrame(tick);
})();
}

// A language picked from the menu is remembered, so the site stops choosing one by country or browser.
document.addEventListener('click', e => {
  const a = e.target.closest('a[hreflang]');
  if (a) document.cookie = `lang=${a.hreflang.startsWith('zh') ? 'zh' : 'en'}; path=/; max-age=31536000; samesite=lax; secure`;
});
