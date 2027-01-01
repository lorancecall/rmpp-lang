# rmpp-lang design

rmpp-lang is one add-on for the languages used on the reMarkable Paper Pro (OS 3.29, Qt 6.10.3). It grows out of
rmpp-korean. The core is language-neutral (English and the typed-text font only); every language, Korean
included, is an add-on in `languages/<code>/` that the user picks when installing. The composition engine and the
conversion (Hanja, kana, pinyin) live in the core; an add-on's manifest turns them on.

Status: released, as the package `rmpp-lang` and one package `rmpp-lang-<code>` per language. Add-ons: Korean,
Japanese, Chinese, Russian, Bulgarian.

## Goals

1. **Settings > Languages**: turn languages on and off; per language a keyboard (where one exists) and a font.
2. **Fonts per language**, including the font of typed text, installable from outside with a language tag
   (`rmpp-lang font add X.ttf --lang ko`, or `font get "Family" --lang ko` for Google Fonts OFL families).
3. **Keyboards**: Korean 2-beolsik (on-screen, Type Folio, Bluetooth, USB; Ctrl+Space / right Alt; 한/EN
   indicator) and Russian ЙЦУКЕН as add-ons; more later (see "Next keyboards").
4. **A contract for other add-ons**: rmpp-hwr (v0.3) reads the language list and fonts from rmpp-lang.

Language codes: `en` and `latin` in the core (`latin` = the font of typed Latin text, not a language one turns
on); add-ons `ko`, `ja`, `zh`, `ru`, ... (rmpp-hwr uses the same codes).

## Pieces

| Piece | Where | What |
|---|---|---|
| `librmpp-lang.so` | `/usr/lib/rmpp/rmpp-lang/`, linked as `/usr/lib/rmpp/preload.d/50-rmpp-lang.so` | Loaded into xochitl by rmpp-preload. `lang.cpp`: settings, fonts, add-ons, Settings page; `hangul.cpp`: Hangul composition (used by the ko add-on). |
| `rmpp-lang.rcc` | `/usr/lib/rmpp/rmpp-lang/` (path in `RMPPLANG_RCC`, set by rmpp-preload's `env.d`; same default) | QML of the Settings page and its icon. (On-screen layouts come with the add-ons.) |
| `rmpp-lang` | `/usr/lib/rmpp/rmpp-lang/rmpp-lang` | Paper Pro command (POSIX sh): languages, keyboards, fonts, probe. |
| `tools/rmpp-lang.py` | computer | Same commands over ssh; uploads font files; fetches OFL families from google/fonts. |
| `lang.conf` | `/home/root/.config/rmpp-lang/lang.conf` | Settings, `key=value`. Written by the Settings page and the command. |
| `state.json` | `/home/root/.config/rmpp-lang/state.json` | What the add-on applied (for rmpp-hwr and the command). |
| fonts | `/home/root/.local/share/fonts/rmpp-lang/<code>/*.ttf\|otf\|ttc` | One folder per language. |

The library and resources must be on the root file system: xochitl starts before the encrypted `/home` is
mounted (3.6 s vs 14.5 s on OS 3.29.1), and ordering xochitl after `home.mount` hangs the boot on the logo (the
Paper Pro then falls back to the other OS partition). Since 0.3.2 every rmpp root-fs file is under one folder,
`/usr/lib/rmpp/` (rmpp-lang in `/usr/lib/rmpp/rmpp-lang/`); the only file outside it is rmpp-preload's xochitl
drop-in. Up to 0.3.1 they were in `/usr/lib/rmpp-lang` and `/usr/bin/rmpp-lang`. Everything the user changes
lives in `/home` and survives OS updates. The add-on polls the settings file and the font folders every
1.5 s, so the command, the PC tool, a file copied over USB/ssh and the Settings page all take effect the same way.

### lang.conf

```ini
languages=ko,en          # on, in order (keyboard switching order; also decides Han characters); en is always on;
                         # default "en", each add-on's postinstall adds itself (rmpp-lang lang on <code>)
keyboard.ko=1            # the language's keyboard (0 = fonts only; physical switching and indicator skip it)
font.ko=NanumMyeongjo    # family for Korean; empty or missing = the device default
font.ja=
font.zh=
font.latin=              # typed Latin text (experimental)
latin.replaces=reMarkable Serif Small   # which of xochitl's document families font.latin replaces (the default)
```

### state.json (contract for rmpp-hwr)

```json
{ "version": 1,
  "languages": [
    { "code": "ko", "name": "Korean", "native": "한국어", "enabled": true, "priority": 0,
      "keyboard": true, "font": "NanumMyeongjo",
      "families": ["NanumMyeongjo", "Noto Sans KR"],
      "files": [{ "path": "/home/root/.local/share/fonts/rmpp-lang/ko/NanumMyeongjo-Regular.ttf",
                  "families": ["NanumMyeongjo"] }] } ] }
```

`enabled` + `priority` give the language list; `font` (or the first of `families` when empty) is the font to draw
with; `files` are paths a renderer outside Qt (rmpp-hwr's ink glyphs) can open. `keyboard` is `null` where
rmpp-lang has no keyboard for the language. The file is rewritten whenever something changes; readers should
treat unknown keys as optional.

### fonts.json (one font per language, for drawing outside Qt)

The developer's decision: each language has one font, chosen centrally in rmpp-lang; other add-ons (rmpp-hwr's
Convert to ink) draw with it and offer no font choice of their own.
`/home/root/.config/rmpp-lang/fonts.json`, rewritten with state.json:

```json
{ "version": 1,
  "languages": {
    "ko":    { "family": "Noto Sans KR", "file": "/usr/share/fonts/ttf/noto/NotoSansKR-VariableFont_wght.ttf", "chosen": "" },
    "ja":    { "family": "Noto Sans JP", "file": "/usr/share/fonts/ttf/noto/NotoSansJP-VariableFont_wght.ttf", "chosen": "" },
    "en":    { "family": "Noto Sans", "file": "/usr/share/fonts/ttf/noto/NotoSans-VariableFont_wdth,wght.ttf", "chosen": "" },
    "latin": { "family": "Noto Sans", "file": "/usr/share/fonts/ttf/noto/NotoSans-VariableFont_wdth,wght.ttf", "chosen": "" } } }
```

- `chosen`: the user's choice (`""` = default). `family` / `file`: what is actually used, always a readable file.
- The file is a font rmpp-lang registered (the "Regular" one of the family when it has several), else fontconfig's
  match (`fc-match "<family>:style=Regular"`). xochitl's own "reMarkable Sans" (en/latin default) is not a file:
  fontconfig's substitute is given and `family` names it. Files may be variable fonts or .ttc collections.
- Every installed language has an entry (enabled or not); use state.json for which are on.
- Fonts outside rmpp-lang's folders (the OS's `/usr/share/fonts`, fonts a user put anywhere fontconfig looks, e.g.
  `/home/root/.local/share/fonts/<any>/`) are offered and used but never moved or deleted by rmpp-lang.

## Fonts

### Per-script fallback (works)

Qt 6.8+ has `QFontDatabase::setApplicationFallbackFontFamilies(QChar::Script, families)`. The families are tried
before the platform (fontconfig) fallbacks whenever the requested font lacks a glyph. xochitl's own fonts
("reMarkable Sans", "reMarkable Serif Small") have no Hangul, kana or Han, so for those scripts the fallback
decides what the user sees, everywhere: UI, file names, keyboard, typed text.

| Language | Scripts set (from the add-on's manifest) |
|---|---|
| ko | Hangul, + Han |
| ja (add-on) | Hiragana, Katakana, + Han |
| zh (add-on) | Bopomofo, + Han |
| ru (add-on) | Cyrillic (no font set: reMarkable Sans covers it) |

Han (CJK ideographs) is shared: the fonts of the enabled languages are listed in `languages` order, so Hanja in
Korean text follows the Korean font when `ko` comes first, and Japanese users can put `ja` first
(`rmpp-lang lang first ja`). Font files are registered with `QFontDatabase::addApplicationFont` (no fontconfig
cache rebuild, no restart).

Measured on the Paper Pro (OS 3.29.1, Qt 6.10.3):

- Setting a fallback at runtime changes the UI at once (file names, Settings, the keyboard): installing
  NanumMyeongjo for `ko` turned "필기테스트" in My files into Myeongjo within the 1.5 s poll, no restart.
- Typed text on the canvas: new and edited text blocks use the fallback (Hangul, Hanja and kana in the chosen
  fonts). Text blocks of a document opened before the change, and blocks not edited since, kept their previous
  look in the test, also after a restart; xochitl seems to keep the laid-out glyphs of existing blocks. To be
  checked further (does editing a block, or a page re-render after zooming, refresh it?). The Settings page says
  "applies to new text" until this is understood.
- Qt's font cache is per thread and xochitl lays out canvas text in another thread, so the add-on applies the
  settings once at startup (before that thread exists) and then on every change; a font change can need the
  document to be reopened.

### Base font of typed Latin text (experimental)

xochitl draws typed text with "reMarkable Sans" (its UI uses the same family, "reMarkable Serif Small" for titles).
A per-script fallback cannot change Latin (the family has those glyphs), so rmpp-lang interposes Qt functions
(LD_PRELOAD wins over libQt6Gui):

- First try: `QFont::setFamily` / `QFont(family, ...)` called from xochitl's code -> the **whole UI** turned to
  the replacement (xochitl sets the application font from its own code). Not usable.
- Now: only `QTextLayout::setFont` called from xochitl's code (the canvas text layout; QML text goes through
  QtQuick and is not touched). New typed text showed in EB Garamond, the UI stayed reMarkable Sans.
- `latin.replaces` lists the families replaced (comma-separated, default `reMarkable Serif Small`); the replacement
  is put first with the original second, so missing glyphs still come from xochitl's font and the fallbacks.
- Experimental and off by default (`font.latin` empty). It depends on xochitl internals (which function lays out
  canvas text) and has to be re-checked on every OS update.

### Sync and PDF export

- **Sync**: documents store the text and its paragraph styles, not fonts. Other devices and the reMarkable apps
  show their own fonts; nothing rmpp-lang changes is uploaded. A missing font on the Paper Pro only changes how this
  Paper Pro draws the text.
- **PDF export** (made on the Paper Pro by xochitl): expected to use the same layout and therefore embed the chosen
  fonts (Hangul in the Korean font, Latin in `font.latin` when set). Not tested yet; check that the exported PDF
  embeds the font subset and that line breaks match the screen. The font's license must allow embedding (OFL does).
- **Handwriting conversion and search** work on text, not glyphs: unaffected.

## Keyboards

The Korean keyboard is rmpp-korean's code: the Hangul composition engine (`src/hangul.cpp`) stays in the core
and is active while the input language's manifest says `input=compose:hangul` (`languages/ko`); the `ko_KR`
on-screen layout comes with the add-on (`ko.rcc`), the 한 label from its `label=`. `keyboard.ko=0` turns off
physical-keyboard switching and the indicator for it. Which on-screen layouts exist stays xochitl's own setting
(Settings > Language & keyboard), where Korean appears because the layout is registered.

**The language key** is rmpp-lang's, in one place for every text field: a 한 / EN key laid over the keyboard's
globe key (bottom left; xochitl shows the globe key when two or more layouts are on). It cycles rmpp-lang's
languages in Settings order (as Ctrl+Space and right Alt do) and shows the current one; the globe key would cycle
only xochitl's layouts. With one layout there is no globe key, and the key sits above the keys at the right. It is
hidden on passcode / PIN screens. The format bar no longer carries a language button.

**Keyboards without the format bar** (rmpp-textobj's edit box, other add-ons' fields, dialogs open the keyboard
without xochitl's format bar): rmpp-lang shows a bar of the format bar's height above the keys while the language
needs it, and the conversion button with its candidate bar (漢 / 変 / 汉) and the 옛 palette attach to it as to the
format bar (`syncKeyboardOverlay` in `hangul.cpp`, `keyboardBar()`).

Adding a keyboard:

- **Alphabet layouts** (one key = one character, e.g. Greek, Cyrillic): an add-on with
  `keyboards/<locale>/keyboard_layout.json` and `keymap.conf` (see `languages/ru`). No code.
- **Composition** (Korean, later Vietnamese Telex): an engine in the core (`hangul.cpp`), chosen by the add-on's
  `input=compose:<name>`.
- **Conversion IMEs** (Japanese kana-kanji, Chinese pinyin): need a candidate bar and a dictionary
  (e.g. libkkc/mozc-style data, libpinyin/rime). Out of scope for now; fonts come first.
- **Conversion in a composing language** (Korean Hangul -> Hanja): the add-on's `convert=` and dictionary,
  the candidate bar of the core (`hanja.cpp`); see "Hanja conversion" below.
- **Right-to-left** (Hebrew, Arabic): layout is easy, but xochitl's text editing and cursor movement must be
  checked with bidirectional text first.

### Hanja conversion

- **Trigger**: the 漢 button on the keyboard's format bar (or rmpp-lang's bar where there is none; shown while the input
  language has `convert=hanja`), or the Hanja key / F9 of a physical keyboard.
- **What is converted**: the selection if there is one (a word of up to 16 characters; an old
  syllable takes 2-3), else the Hangul syllables right before the cursor: candidates for the longest run first (한국어 -> 韓國語), then shorter ones down to the
  last syllable (語 for 어), as in the usual Korean IMEs. Text comes from the field's
  `ImSurroundingText` / `ImCursorPosition` (the Hangul engine already relies on them).
- **Candidate bar**: over the format bar, Hanja with its meaning ("옳을 가"), numbered; ‹ › page. A page has
  fewer candidates while the 옛 button is shown, so › stays clear of it. Physical keys
  while it is open: 1-9 pick, Left/Right/Space/Tab page, Esc closes, any other key closes it and types.
  Typing on the on-screen keyboard closes it too. A pick replaces nothing if the text, the cursor or the selection
  changed since the lookup, or the field is gone.
- **Replacement**: an input-method commit replacing the syllables before the cursor (`setCommitString(hanja,
  -len, len)`) or the selection; the Hangul engine sees a non-jamo commit and ends its syllable.
- **Dictionary**: `languages/ko/dict/hanja.txt` from libhangul's `data/hanja/hanja.txt` (BSD-3-Clause, header
  kept), rebuilt with `tools/hanja-dict.py`: `reading:hanja:meaning`, sorted by the reading's UTF-8 bytes; within a
  reading, entries with a meaning first (韓國 before 寒國). 303k entries, 6.4 MB; the core memory-maps it and
  binary-searches, so xochitl's memory does not grow.
- **Later**: learn the user's picks (move them first), Hanja -> Hangul back.

### Japanese and Chinese typed in Hangul

Hangul was used from the start to write the readings of Chinese characters (Dongguk Jeongun, 1448) and the
Mandarin of its day (Hongmu Jeongun Yeokhun, 1455). The ja and zh add-ons use it the same way: the user types the
sound in Hangul on the Korean keyboard and converts the Hangul before the cursor with the same candidate bar as
Hanja (button 変 for ja, 汉 for zh; Hanja key / F9).

- **Add-on**: `input=compose:hangul`, `layouts=ko_KR`, `requires=ko` (the layout comes from the ko add-on),
  `keyboard_default=0` (off until turned on in Settings, so a fonts-only user is not given a Hangul keyboard),
  `convert=kana|pinyin`, `convert_dict=`, `convert_map=`. Indicator labels 日 / 中.
- **Reading table** (`convert_map`, `syllable<TAB>reading reading ...`): one or two Hangul syllables -> readings,
  strict one first. `^syllable` lines give the order at the start of a word.
  - ja (`tools/ja-dict.py`): one syllable -> kana. Plain ㄱ ㄷ ㅈ try both voicings (가 = が / か; at the start of a
    word か first, as Korean spelling writes it), long vowels are optional (도 = と, とう), ㄴ ㅇ ㅁ finals = ん,
    ㅅ ㄱ ㄷ ㅂ finals = っ, 쟈/자 = じゃ, 쓰/츠 = つ, particles 와 = は, 에 = へ, 오 = を.
  - zh (`tools/zh-dict.py`): Korean spelling of Mandarin (외래어 표기법) and common variants, one or two syllables
    per pinyin syllable (중 = zhong, 궈 = guo, 베이 or 베 = bei, 즈 or 지 = zhi); tones are not typed.
- **Search**: all readings of the run whose prefixes exist in the dictionary (binary search on the sorted file),
  at most 48 readings / 4000 steps. ja adds SKK okurigana (stem key `かk` + the typed ending, up to 4 kana).
- **Order**: zh by frequency (rime essay). ja has no frequencies: the readings' words in turns (first of each,
  then second of each), then the kana of readings that matched, okurigana forms, plain hiragana and katakana.
  Checked on a PC: 도쿄 -> 東京 (2nd), 가이샤 -> 会社, 간지 -> 漢字, 지칸 -> 時間 (2nd), 니혼고 -> 日本語,
  다베마스 -> 食べます, 아리가토 -> 有難う, 중궈 -> 中国, 베이징 -> 北京, 니하오 -> 你好, 워아이니 -> 我爱你.
- **Dictionaries**: ja `dict/ja.txt` from SKK-JISYO.L (GPL-2.0-or-later, 237k entries, 6.6 MB); zh `dict/zh.txt`
  from rime luna_pinyin + essay (LGPL-3.0), converted to Simplified with OpenCC (Apache-2.0), 348k entries, 8 MB.
- **Later**: phrase conversion (several words at once), a Traditional Chinese option, learning the user's picks,
  live kana while typing.

### Old Hangul (ko input method "old")

Settings > Languages > Korean > Old Hangul (a switch: `method_toggle=old`; indicator 옛). The 옛 button on the format bar opens rows of
letters: archaic letters ㆍ ㅿ ㆆ ㆁ ㅸ ㅱ ㆄ ㆅ ㅹ, initial clusters ᄢ ᄣ ᄧ ᄩ ᄠ ᄡ ᄭ ᄯ ᄲ ᄶ, the sibilants used for
Mandarin in Hongmu Jeongun Yeokhun ᄼ ᄾ ᅎ ᅐ ᅔ ᅕ, and the tone dots (방점) 〮 〯. A tap types the letter, and the
Hangul engine composes it with the 2-beolsik keys: ㆍ+ㅣ = ㆎ, ㆍ+ㆍ = ᆢ, ㅿ ㆁ ㆆ ㅱ ㅸ ㆄ also as finals, ㄹㆆ ㄹㅿ finals.
A syllable with an old letter is written as conjoining jamo (U+1100 L, U+1161 V, U+11A8 T); modern syllables stay
precomposed, so modern typing is unchanged. The OS's Noto Sans KR has every conjoining jamo, the 방점 and the
ljmo / vjmo / tjmo features that draw them as one syllable (checked with fontTools). 방점 go in as they are, after
the syllable. Later: physical-keyboard keys for the old letters; 방점 as Mandarin tones in the zh Hangul method
(needs a dictionary with tones, e.g. CC-CEDICT).

### Old letters by long press and swipe (old_letters=1: ko Old Hangul, zh Hangul method)

- **No long press**: a key's list in keyboard_layout.json does hold long-press choices (built-in pl_PL
  `"e": ["e", "è", ...]`), but such keys type on release, which felt slow; dropped for swipes.
- **Hardware keyboards**: a tap of left Alt alone turns the jamo just typed into the next letter of its row
  (ㅈ -> ᅎ -> ᅐ -> ㅈ, ㅅ -> ᄼ -> ᄾ -> ㅿ -> ㅅ, ㅇ -> ㆁ -> ㆆ, ㅎ -> ㆆ -> ㆅ, ㄹ -> ㅿ, ㅂ -> ㅸ, ㅁ -> ㅱ, ㅍ -> ㆄ, ㅏ -> ㆍ);
  right Alt stays the language switch. Verified with a Bluetooth keyboard. xochitl hands one key event to the
  app's filter once per object on its way (the window first, then the focused item, then its parents), so the
  "Alt alone" state is read and cleared only on the focused item's copy; the window's copy used to clear it first.
- The language button stays 한 with Old Hangul on: the 옛 button on the format bar already shows it.
- **Initial clusters typed letter by letter** (Korean Old Hangul only): while the block has no vowel yet, consonants
  combine into an initial cluster: ㅂㅈ -> ᄧ, ㅂㅌ -> ᄩ, ㅂㄷ -> ᄠ, ㅅㄱ -> ᄭ, ㅂㅅㄱ -> ᄢ, ㅂㅇ -> ㅸ, ㅇㅇ -> ᅇ,
  ㅎㅎ -> ㆅ, ㄱㄱ -> ㄲ ... (table `CLUSTERS` in src/hangul.cpp). After a syllable without a final the first consonant
  still becomes the final (갑자 stays 갑자); a cluster there comes from the 옛 palette.
- **Swipe**: keys type on press (seen with a touch probe, 4-40 ms after the touch begins); a touch on the keyboard
  that ends 40 px or more left / right / up replaces the jamo just typed: ㅈ ㅊ ㅅ left = 치두음 ᅎ ᅔ ᄼ (z c s),
  right = 정치음 ᅐ ᅕ ᄾ (zh ch sh) -- the long stroke of the letter points that way --, up = ㅿ (ㅅ ㄹ), ㆁ (ㅇ),
  ㆆ (ㅎ), ㅸ (ㅂ), ㅱ (ㅁ), ㆄ (ㅍ), ㆍ (ㅏ). xochitl types a swiped key's Shift letter (ㅆ ㅉ ㅃ), mapped the same.
  Small gray dots next to the letter, on each side a swipe works (a layer over the painted keyboard). A key press
  repaints the keyboard over that layer, so the dots are redrawn 350 ms and 1 s after each touch on the keys.
- **zh Hangul method**: zh.map also has the first syllable with an old initial as conjoining jamo (ᅐᅮᆼ = zhong,
  ᅎᅳ = ze / zi, ᅀᅳ = re / ri, ᅗᅡᆫ = fan); plain letters still match everything. On rime data: 즈 1015
  candidates -> ᅐᅳ 713 / ᅎᅳ 308, 스 704 -> ᄼᅳ 259, 르 71 -> ᅀᅳ 28.

### Input methods to choose from (zh, ja)

A language can offer several input methods (`methods=`, first = default; names in the language itself); the user
picks one in Settings > Languages > (language) > Input (a popup, like the font), or with `rmpp-lang method CODE NAME` (`method.<code>` in lang.conf). The manifest's
`key@method=` values override the plain keys for that method (input, layouts, requires, keyboard_name, label,
convert, convert_dict, convert_map, convert_simplify). zh offers:

- `pinyin` (default, 拼音): letters on the Latin layout, the standard Chinese input: the letters before the cursor are the pinyin
  (no tones), candidates are the exact words then words starting with it (prediction), by frequency. Space
  converts, and picks the first candidate while the bar is open; 汉 / Hanja key / F9 also convert.
- `hanja`: Korean Hanja readings (중국 -> 中国 / 中國) for those who know Hanja through Sino-Korean readings:
  the ko add-on's word dictionary (`convert_dict@hanja=@ko/dict/hanja.txt`, `@code/` = another add-on's folder),
  each word in Simplified (OpenCC, `dict/t2s.txt`) and Traditional.
- `hangul` (韩文注音): Mandarin sounds in Hangul (중궈 -> 中国), as above.

ja offers `romaji` (default, ローマ字入力: nihongo -> 日本語, Hepburn and kunrei-shiki, っ by a doubled
consonant, ん by n / nn / n', ー by -, table `dict/romaji.map`; Space converts and picks) and `hangul`
(ハングル入力: 니혼고 -> 日本語). A reading table whose keys are Latin letters makes the run the letters before the
cursor.

### Next keyboards

On-screen layouts xochitl 3.29 already ships (locale ids in the binary): bg_BG, ca_ES, cs_CZ, da_DK, de_AT,
de_DE, el_GR, en_CA, en_GB, en_US, es_ES, es_US, et_EE, eu_ES, fi_FI, fr_CA, fr_FR, ga_IE, gl_ES, hr_HR, hu_HU,
is_IS, it_IT, lt_LT, lv_LV, nl_BE, nl_NL, no_NO, pl_PL, pt_PT, ro_RO, sk_SK, sl_SI, sv_SE. Type Folio hardware
layouts: US, UK, German, Spanish, French, Italian, Nordic.

Candidates, roughly by demand seen in public reviews and community projects (Reddit could not be searched from
here, so this ranking is weak and should be checked by hand):

| Language | Kind | Font on device | Work |
|---|---|---|---|
| Japanese, Chinese | conversion IME | Noto Sans JP / SC (OS, variable) | large: candidate bar + dictionary |
| Russian, Ukrainian | alphabet (Cyrillic) | Noto Sans | small: layout json (bg_BG shows Cyrillic works) + physical key map |
| Turkish | alphabet (Latin + ğ ı ş) | Noto Sans, reMarkable Sans | small |
| Polish, Romanian, Croatian, Lithuanian, Latvian on the **Type Folio** (AltGr letters) | physical key map | yes | small: the on-screen layouts exist; physical AltGr mapping in the event filter |
| Hebrew, Arabic | alphabet, right-to-left | Noto Sans Hebrew / Arabic | medium: check bidi editing first |
| Vietnamese | Latin + tone composition (Telex/VNI) | Noto Sans | medium: composition filter like Hangul |

Suggested order after Korean: Cyrillic (ru, uk) and Turkish as plain layouts, Type Folio AltGr letters, then
Vietnamese (composition), then Japanese/Chinese IMEs.

## Language add-ons

The core package `rmpp-lang` contains the library (with the composition engines), the Settings page, the command
and the two entries every Paper Pro has: `en` and `latin` (the typed-text font). Every language, Korean included, is
an add-on: a folder in this repository, packaged as `rmpp-lang-<code>` (depends on `rmpp-lang`), chosen at install
time (`default=1` preselects it; Korean has it). Adding a language = adding a folder; the core is not rebuilt.

### In the repository

```
languages/<code>/
  language.conf            # manifest (required)
  keyboards/<layout>/keyboard_layout.json   # on-screen layouts, xochitl format (optional)
  keyboards@<method>/<layout>/keyboard_layout.json   # on-screen layouts of one input method (optional, core 0.3.3)
  keymap.conf              # physical-keyboard map (optional; keymap@<method>= names another file per method)
  fonts/                   # font files shipped as they are (optional; OFL or similar)
  fonts.conf               # fonts downloaded at package build time (optional)
  LICENSE-fonts            # license text of the fonts (required when fonts/ or fonts.conf is present)
```

`<code>`: lowercase ISO 639-1 (`ja`, `zh`, `ru`, `uk`, `tr`, `vi`, `he`, ...), a region suffix only when needed
(`zh-hant`). Reserved for the core: `en`, `latin`. The code set is shared with rmpp-hwr and the rmpp-hwr-db dataset:
ISO 639-1 plus the variants listed in rmpp-hwr-db `scripts/languages.py` (`VARIANTS`, now `zh-hant`); a new
variant is added there first.

`language.conf` (key=value, `#` comments, UTF-8; read by the core, the package build and the installer):

```ini
format=1                   # manifest format version
code=ru
name=Russian               # English name
native=Русский             # name in the language
summary_en=Russian keyboard (ЙЦУКЕН) on screen and on Type Folio, Bluetooth and USB keyboards
summary_ko=러시아어 키보드(ЙЦУКЕН): 화면 키보드와 Type Folio·블루투스·USB 키보드
version=0.1.0              # add-on version (package pkgver)
min_core=0.1.0             # oldest rmpp-lang core that understands this add-on
scripts=Cyrillic           # Qt script names whose fallback font this language decides (see below)
han=0                      # 1 = also decides Han characters, in language order (ja, zh)
input=layout               # layout | compose:<name> (built into the core: hangul, later telex) | none (fonts only)
layouts=ru_RU              # on-screen layout ids = folder names under keyboards/ ("" = none)
rtl=0                      # 1 = right-to-left (the Settings page warns that editing is not checked yet)
font=                      # default family ("" = device default); the user can pick another
families=Noto Sans         # device families worth offering besides the add-on's fonts (comma-separated)
default=0                  # 1 = preselected in the installer menu
label=                     # text of the language key ("" = the code in capitals; ko: 한)
keyboard_name=ЙЦУКЕН       # how Settings names the layout ("" = the layout ids)
sample=Здравствуйте, хорошего дня · 123   # Settings sample line in the chosen font
sample_plain=              # shown instead for fonts that cannot render `sample` (missing glyphs, uncomposed old
                           # Hangul jamo); ko: Hunminjeongeum in old Hangul, plain = the same line in modern Korean
convert=                   # conversion offered by the core: hanja | kana | pinyin ("" = none); ko: hanja
convert_dict=              # its dictionary, relative to the add-on folder; ko: dict/hanja.txt
convert_map=               # Hangul -> reading table for kana / pinyin; ja: dict/ja.map ("" with pinyin = letters)
convert_simplify=          # Traditional -> Simplified table for the candidates (zh hanja method)
methods=                   # input methods the user can choose, first = default (zh: hangul pinyin hanja)
method_name.<m>=           # how Settings names method <m>; key@<m>= overrides key for that method
keymap=keymap.conf         # physical-keyboard map file; keymap@<m>= one per input method (bg: keymap-phonetic.conf)
method_toggle=             # a method that is an on/off option on top of the first (ko: old) -> a switch in Settings
method_description=        # text under that switch
requires=                  # add-ons this one needs, comma list (ja, zh: ko, whose layout they type on); the
                           # packages depend on rmpp-lang-<code> and the installer selects them too
keyboard_default=1         # 0 = keyboard off until the user turns it on (ja, zh)
```

**A layout per input method** (core 0.3.3; bg: BDS, new and traditional phonetic; `tools/bg-keyboards.py`). xochitl names an on-screen layout by its locale
(`QLocale(id).language()`), so a second id such as `bg_BG_phonetic` shows up as a second, identical "Bulgarian"
entry in Settings > Language & keyboard. Instead the add-on has one id (`layouts=bg_BG`): `keyboards/bg_BG/` is the
default method's layout (in `<code>.rcc`, registered at startup), `keyboards@phonetic/bg_BG/` is built into
`<code>/keyboards@phonetic.rcc` in the /home part. While that method is chosen the core registers the overlay and
registers `<code>.rcc` again behind it (Qt serves a file from the first registered resource that has it), so the
method chosen in Settings > Languages switches the physical keys (`keymap@<m>=`) and the on-screen keyboard together.
At boot /home is not mounted yet: the overlay follows within seconds, before the keyboard is first shown.

Script names: `Latin Greek Cyrillic Armenian Hebrew Arabic Devanagari Bengali Thai Lao Georgian Hangul Hiragana
Katakana Bopomofo Han Ethiopic Khmer Mongolian Tibetan` (`QChar::Script_<name>`; unknown names are ignored).

`keymap.conf` (physical keyboards, positions of a US keyboard):

```ini
# key = character [shifted]          letters a-z, digits, and ` - = [ ] \ ; ' , . /
q = й Й
w = ц Ц
[ = х Х
# AltGr / right Alt layer (only for languages whose toggle is not right Alt)
altgr.a = ą Ą
```

`fonts.conf` (one font per line: URL, SHA-256, file name):

```
https://github.com/notofonts/noto-cjk/raw/<commit>/Sans/OTF/Japanese/NotoSansCJKjp-Regular.otf  <sha256>  NotoSansCJKjp-Regular.otf
```

### On the Paper Pro

| What | Path | Why there |
|---|---|---|
| Manifest, keymap, fonts | `/home/root/.local/share/rmpp-lang/languages/<code>/` (`language.conf`, `keymap.conf`, `fonts/*`) | Package files in /home survive OS updates. |
| On-screen layouts | `/usr/lib/rmpp/rmpp-lang/languages/<code>.rcc` (`languages/` next to `RMPPLANG_RCC`; copied by postinstall / postupgrade / reenable from the package's copy in `/home/root/.vellum/share/`) | xochitl starts before /home is mounted; layouts must be registered at startup. The package build makes it with `rcc` from `keyboards/` (prefix `/`, files `misc/keyboards/<layout>/keyboard_layout.json`). Up to 0.3.1: `/usr/lib/rmpp-lang/languages/`. |

The core registers every `<code>.rcc` in `languages/` next to `rmpp-lang.rcc` at startup, and lists every
`/home/root/.local/share/rmpp-lang/languages/*/language.conf` (polled with the other files, so an add-on installed
or removed shows up in Settings > Languages within seconds; a new on-screen layout needs one xochitl restart,
which the package does anyway). Fonts in an add-on's `fonts/` are registered like user fonts; user fonts keep
their own folder (`/home/root/.local/share/fonts/rmpp-lang/<code>/`). A newly installed add-on is turned on
(appended to `languages=`) by its postinstall: `rmpp-lang lang on <code>`; removing it leaves `lang.conf` alone
(the core ignores codes without a manifest).

Physical keyboards: Ctrl+Space / right Alt cycle through the enabled languages that have `input` other than
`none` (with only Korean on, this is today's Korean/English toggle); the indicator shows the language's label.

### Packaging (rmpp-packages `scripts/lang-addons.py`)

For each `languages/<code>/` of a tagged rmpp-lang release: `pkgname=rmpp-lang-<code>`, `pkgver=` the manifest
`version`, `depends="rmpp-lang>=<min_core>"`, `pkgdesc=` `summary_en`, license GPL-3.0-only plus the fonts'
license. Files: the folder minus `keyboards/` and `fonts.conf`, plus downloaded fonts (checked against SHA-256) and
`<code>.rcc`. postinstall/postupgrade/reenable copy the rcc to `/usr/lib/rmpp/rmpp-lang/languages/`, postinstall
runs `rmpp-lang lang on <code>`; xochitl restarts only when a layout was added or removed; preremove deletes the rcc.

## Glyph files

Pen strokes for text that is written on a page as ink (rmpp-textobj's text objects, rmpp-hwr's Convert to ink):
each add-on can ship `glyphs.rmgl`, the centre lines of its font, so packages that draw text depend on rmpp-lang
instead of carrying fonts. Built by `tools/glyphs/glyphs.py build <code>` from the manifest's `glyph_font=` (a name in
`tools/glyphs/fonts.conf`: pinned google/fonts URL, SHA-256, OFL notice) and `glyph_chars=` (character sets, below),
and committed: CJK files take long to build and change only with the font or the character sets. The method is
rmpp-hwr's `ink/glyphs.py` (render at 160 px, Zhang-Suen thinning, skeleton graph, spur removal, joining straight
continuations, Ramer-Douglas-Peucker), so the strokes match its `glyphs.json`.

On the Paper Pro: `/home/root/.local/share/rmpp-lang/languages/<code>/glyphs.rmgl` (part of the add-on's files,
installed and removed with `rmpp-lang-<code>`). A reader looks a character up in the file of the text's language
(state.json order), then in the other add-ons' files, then in its own `glyphs.json`.

Who holds which characters (the developer's decision): ASCII lives only in rmpp-textobj's `glyphs.json`; every
other character lives only in rmpp-lang, and the language files carry no ASCII (the space excepted). So Hangul
comes from `rmpp-lang-ko` alone: its file holds all 11,172 syllables, a superset of the 2,350 KS X 1001 syllables
that rmpp-hwr's `glyphs.json` used to carry. Without an add-on, its script falls back to nothing (the reader
leaves those characters out); no language file relies on another one or on `glyphs.json` for anything but ASCII.
The files are mapped and searched per character, so their size costs disk space in /home, not memory. A full
build of all five takes about ten minutes on a PC (`--jobs` = cores).

| Add-on | glyph_font | glyph_chars | Glyphs | Size |
|---|---|---|---|---|
| ko | NotoSansKR | `ksx1001,hangul,punct` | 17,023 | 3.8 MB |
| ja | NotoSansJP | `kana,jisx0208,punct` | 6,901 | 2.0 MB |
| zh | NotoSansSC | `gb2312,punct` | 7,461 | 2.0 MB |
| ru, bg | NotoSans | `cyrillic,punct` | 172 | 21 KB |

Character sets: `ascii`, `punct` (common non-ASCII punctuation), `cyrillic` (U+0400-045F, U+0490-04BF), `gb2312`
(GB 2312 symbols and 6,763 hanzi), `kana`, `jisx0208` (JIS X 0208: symbols, kana, level 1-2 kanji), `ksx1001`
(KS X 1001: symbols, jamo, 2,350 Hangul, 4,888 hanja), `hangul` (11,172 syllables + compatibility jamo),
`U+XXXX-YYYY`. Characters the font lacks are left out; whitespace is left out except the space (advance only).

Format `RMGL` version 1 (agreed with rmpp-hwr, which has the C++ reader; `glyphs.py` has `read_rmgl` / `write_rmgl`),
little-endian, made to be mapped and searched without parsing:

| Offset | Type | Field |
|---|---|---|
| 0 | char[4] | `RMGL` |
| 4 | u16 | version (1) |
| 6 | u16 | flags (0) |
| 8 | u32 | glyph count N |
| 12 | f32 | baseline (em, y down; 0.82) |
| 16 | u32 | metadata length M |
| 20 | u8[M] | metadata: UTF-8 JSON `{"lang", "font", "notice", "chars", "source"}` |
| 20+M, padded to 4 | N x `{u32 codepoint, u32 offset}` | index, sorted by codepoint; offset from the file start |

- Glyph: `u16 advance`, `u8 stroke count`, then per stroke `u8 point count` and that many `{i16 x, i16 y}`; all
  lengths in em x 4096, y down, 0 = top of the em box, x from the pen position (as rmpp-hwr's glyphs.json). A stroke
  of more than 255 points is split into runs that share their joining point. The space has no strokes.
- `notice` is the font's OFL attribution, which travels with the strokes (they are derived from the font).
- Thinning removes small dots entirely (·, …): the builder adds a short stroke at the centre of every ink
  component left without a skeleton pixel (not done by rmpp-hwr's `ink/glyphs.py` today).

## Settings > Languages

A sidebar row "Languages" (page id 1003; rmpp-bt 1000, rmpp-hwr 1001, rmpp-tailscale 1002).

- **List**: the languages in use in their order (▲ ▼: the order keyboards switch in; the same order decides
  which font draws Han characters shared by ko/ja/zh), then the others; one row per installed language (the add-ons, English, typed text) with a one-line
  summary ("Keyboard on · Font: NanumMyeongjo"). Tapping a row opens its page.
- **Language page**: on/off, keyboard (with where to turn on the on-screen layout), font, a sample line in that
  font, priority ("Move up": shared Han characters use the first language's font), the folder for the user's fonts.
- **Font popup**: the families for the language (the user's, the add-on's, the device's), each shown in its own
  face; the language's default family comes first, marked "· default" (picking it stores `font.<code>=` empty,
  i.e. follow the default); one tap picks a font. Fonts are added and removed outside Settings (decided: no
  remove button): with `rmpp-lang font add|rm` on the Paper Pro or `tools/rmpp-lang.py` from a computer.

Drill-down pages follow xochitl's own Settings (Wi-Fi network details); a popup is used only for the short font
choice, where seeing the faces side by side helps. The page talks to the library through a `QQmlPropertyMap`
(`languages` JSON, `command` string); no map key is named `model`.

## Commands

```sh
rmpp-lang status
rmpp-lang lang list | lang on ja | lang off ja | lang first ja
rmpp-lang keyboard ko on|off
rmpp-lang font add NanumMyeongjo-Regular.ttf --lang ko --use
rmpp-lang font list [--lang ko] | font use "Noto Sans CJK JP" --lang ja | font rm FILE --lang ko
rmpp-lang probe [trace on|off]       # fonts in use, for debugging (/tmp/rmpp-lang-probe.txt); trace on also logs
                                     # hardware keys ([hangul] key= / alt release) to the xochitl journal
python tools/rmpp-lang.py --host rmpp font get "Nanum Myeongjo" --lang ko --use    # from a computer
```

## From rmpp-korean

No migration: rmpp-korean is removed and rmpp-lang installed fresh; release order in [MIGRATION.md](MIGRATION.md).

## Open questions

- Bold/italic of a user font: Qt picks the style from the family's files; a family with only Regular gets
  synthetic bold.
- Variable fonts (the device's Noto Sans KR is one) work as families; weights are not offered separately.
- Google Fonts by name is limited to `ofl/` (SIL OFL) families on purpose.
- Chinese (left to whoever builds the Chinese add-on): the OS ships only Noto Sans SC, so Traditional characters
  are drawn with Simplified glyph shapes. A Traditional variant (`zh-hant` add-on with Noto Sans TC / CJK TC via
  `fonts.conf`) and a sample line whose characters differ between SC and TC (e.g. 骨 直 角 説 說) would make the
  difference visible in Settings.
