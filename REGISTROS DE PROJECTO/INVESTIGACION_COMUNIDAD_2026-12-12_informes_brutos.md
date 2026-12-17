

---

The lightning-bolt thing at the end of the map is not a world. The modern world-select screen has 11 worlds, and Modern Day is the 11th and last. After it sits an "electrical portal/vortex", a crack in time that "will shake and some electricity will appear to crackle" when you tap it. That is almost certainly what the user means. It has no levels, so it is the natural place to hang a new fan world. UNCONFIRMED: whether that vortex can become a real world just by editing data on 13.5.2. Sources: https://plantsvszombies.wiki.gg/wiki/Adventure_Mode_(PvZ2), https://plantsvszombies.wiki.gg/wiki/Modern_Day

## Package formats
- **RSB and RSG:** RSG holds the resource files, but on PvZ2 it is never a separate file; it lives inside the RSB, which groups files by resolution and region. https://github.com/apples1949/PvZ2ModdingGuide/blob/master/document/english.md
- **RTON:** the game's binary data format. Modders decode it to JSON and encode it back. Some files end in `.json` but are really RTON. (same guide)
- **PTX:** textures. A PTX file holds only the pixels; size and texture format (from `argb_8888` to `rgb_etc1_a_palette`) are stored in the RSB. (same guide)
- **`resources.rton`:** lists atlas sizes, how sprites are cut and named, and their resource groups. When new resources are packed, `__MANIFESTGROUP__/PROPERTIES/RESOURCES.RTON` is kept in sync and new IDs continue after the original `slot_count`. https://github.com/LambdaEd1th/ed1ths-pvz-toolkit
- **PAM (PopAnim):** binary animations. Modders go PAM → JSON → PAM, or PAM → XFL so Adobe Animate can edit them; the sprites have to be copied into `LIBRARY/media`. (guide above)

## Tools and their licences
- **Sen** (Haruma): described as "the all-in-one tool for modding PvZ2". Its repo says GPL-3.0, but the source is now closed: "Sen is no longer remains open sourced". https://harumazzz.github.io/Sen.Environment/, https://github.com/harumazzz/Sen.Environment
- **Twinning** (formerly TwinStar ToolKit): GPL v3; runs on Windows, Linux, macOS, Android and iPhone. https://github.com/twinkles-twinstar/TwinStar.ToolKit
- **Ed1th's PvZ Toolkit** (Rust): AGPL-3.0-or-later; covers RSB/RSG, RTON, PAM, PTX, WEM, BNK and more. https://github.com/LambdaEd1th/ed1ths-pvz-toolkit
- **PyVZ2 / OBBEdit**: GPL-3.0; unpacks and patches RSB/OBB. https://github.com/nineteendo/pyvz2/blob/main/README.md
- **ELM Studio** (level editor): GPL-3.0-or-later because its RTON code comes from Twinning; exports JSON, with experimental RTON. https://github.com/apples1949/elm-studio
- **PvZ2-Helper-Functions-2.0**: MIT; checks and organises plant files, worldmap coordinates, levels and XFL. https://github.com/stuff26/PvZ2-Helper-Functions-2.0
- **PvZ2-Worldmap-Editor**: visual map editor; licence UNCONFIRMED. https://github.com/Temperedscarf9/PvZ2-Worldmap-Editor
- **PvZ2-Modding-SDK**: MIT; a code-hooking library, still work in progress. https://github.com/BlazeyLol/PvZ2-Modding-SDK
- **Gekota** (PAM → Flash) and **pam-viewer**: licences UNCONFIRMED. https://github.com/jiangnangame/Gekota, https://github.com/LambdaEd1th/pam-viewer

Effect on us: GPL and AGPL code cannot be linked into our launcher unless our licence is compatible. Calling these tools as separate programs, or writing our own codec from the documents, avoids that (my inference).

## How a world, level and plant are added (data only)
- **World map:** in an unpacked RSB, `packages/worldmaplist.json` lists the worlds, and each world has `worlds/<name>/worldmap.json`. The workflow is: edit → rename to `worldmap.json` → encode to RTON → replace it in the unpacked folder → repack. The editor claims support for international versions 1.4–1.6 and 6.x+. https://github.com/Temperedscarf9/PvZ2-Worldmap-Editor
- **Levels:** JSON with objects such as `LevelDefinition`, `WaveManagerModuleProperties` and `WaveManagerProperties`, linked by references like `RTID(Wave1@CurrentLevel)`. https://github.com/apples1949/elm-studio, https://en.pvsz2.ru/level/329
- **Plants:** `PlantTypes` points to the art, sound, animation, almanac background and property set. `PlantProperties` holds sun cost, health, cooldown and so on. Plant levels and almanac data are separate files. https://github.com/stuff26/PvZ2-Helper-Functions-2.0. Each entry has `aliases`, `objclass` and `objdata`. https://ernestoam.fandom.com/wiki/Plants_vs._Zombies_2_Internal_Names/Plants (search result only; the page could not be fetched)
- **Limit:** "Resource modification can only be done under the rules set by the program main body." In practice a data-only plant must reuse behaviour classes that already exist in libPVZ2.so; a truly new behaviour needs native code. (ModdingGuide above)
- UNCONFIRMED for 13.5.2: whether world unlock, keys or progress also depend on save or server flags.
- **Warning:** pvzge.com "GP-Next" world and plant guides are for Gardendless, a separate web fan remake. They do not apply to the original binary. https://pvzge.com/en/guide/mod/gp-next-worldmap

## Notable fan projects
- **Reflourished:** asks "what if PvZ2 hadn't ended with Modern Day?" Its worlds include Caliginous Carnival, Hypothermic Hollows, Meteor Z and Steam Ages, plus Epic Realms Fairytale Forest and Lunar Rainbow Market. It ships as an APK whose OBB downloads on first launch. Base game version UNCONFIRMED. https://en.pvsz2.ru/mod/2, https://tvtropes.org/pmwiki/pmwiki.php/VideoGame/PlantsVsZombies2Reflourished
- **AltverZ:** built on PvZ2 9.6; custom Crimson Front world and a reworked Dark Ages. https://en.pvsz2.ru/mod/1
- **ECLISE:** removes microtransactions, adds plant tiers and harder levels. Development ended in May 2023; it continues as Solstice and 3.0. https://tvtropes.org/pmwiki/pmwiki.php/VideoGame/PlantsvsZombies2ECLISE, https://eclisesolstice.miraheze.org/wiki/Main_Page

## Legal
- EA's terms forbid distributing, copying or making derivative works of its content without authorisation. https://tos.ea.com/legalapp/webterms/US/en/PC/09042012
- The mods above ship full APK/OBB files, which is redistribution. Our mods should ship only our own JSON diffs, overlays and original art. They should be applied at runtime to the user's own copy and never bundle EA files. This matches the project's AGENTS.md rules.

---

**1) World Keys and gate keys: REAL. There were three systems, and the user's "second system" is the World Key era (1.7 to 8.9.1).**
- **System A, gate keys (before 1.7):** any zombie in a world had about a 1% chance to drop a key, "regardless of health or speed". The Treasure Yeti and Piñata Parties also gave keys. A gate needed 3 to 5 keys and opened upgrades, plants or Brain Buster paths. Special Delivery (Egypt) and Bronze Matrix (Kongfu, Chinese version) needed only 1. https://plantsvszombies.wiki.gg/wiki/Key
- **These keys were removed in 1.7** (released 11 Dec 2013). Each key became 1,000 coins, and stars and the gates went too. https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Version_1.7 , https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history , https://www.androidpolice.com/2013/12/11/plants-vs-zombies-2-gets-a-massive-update-with-turbo-mode-a-new-world-gigantic-zombies-and-no-more-stars-or-gates/
- **System B, World Keys (1.7 to 8.9.1):** World Keys replaced stars for unlocking worlds. Beating the Gargantuar battle on Day 8 gave one World Key, from 1.7 to 5.2.1. https://plantsvszombies.wiki.gg/wiki/World_Key
  - 5.1.1 removed the Gargantuar statue holding the key in every world except Egypt.
  - From 3.5.1 to 5.3.1, beating Egypt Day 2 gave a free key.
  - 5.3.1 added "Keysplosion": a chain of 10 World Keys after Egypt Day 8. https://plantsvszombies.fandom.com/wiki/World_Key (search snippet only; fandom fetch returned 402)
- **System C, per-world Keys (8.9.1, soft launch 11 May 2021, worldwide 17 May 2021, to now):** Keys came back to unlock worlds and replaced World Keys. "Beating Ancient Egypt - Day 6 will grant the Pirate Seas Key, while the rest can be obtained by beating Dr. Zomboss in the previous world." https://plantsvszombies.wiki.gg/wiki/Key , https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history
- **Did Gargantuars or bosses drop keys?** No source shows a Gargantuar dropping a key as an item. Gargantuars were only added in 1.7, after zombie-dropped keys were removed. Gargantuar battles *awarded* World Keys (1.7 to 5.2.1), and since 8.9.1 Dr. Zomboss levels award Keys. https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Version_1.7 , https://plantsvszombies.wiki.gg/wiki/Key

**2) Saves and profiles.**
- **Local save: REAL.** The Android save is `files/No_Backup/pp.dat` under `Android/data/com.ea.game.pvz2_row` (`pvz2_na` for the North America build). https://plantsvszombies.wiki.gg/wiki/Backup_guide
- **Cloud save: REAL**, but only by linking an EA Account, Google or iCloud. EA says linking is the only way to keep progress and that support cannot restore lost progress. https://help.ea.com/en/articles/plants-vs-zombies/plants-vs-zombies-2/save-your-pvz2-progress-with-icloud-and-google/ (search snippet only; the page timed out)
- **Multiple local profiles: PARTLY REAL (old versions only), UNCONFIRMED in detail.** An EA Answers reply says older versions had a "create new profile" button and 7.0.1 does not. New profiles then appear only after a reinstall or clearing data, and show up in a profile selection box after cloud sync. https://answers.ea.com/t5/Plants-vs-Zombies-2/Multiple-profiles/m-p/7333754 (search snippet only; the page returned 403)
- **How 13.x handles saves offline: UNCONFIRMED.** No source found.

**3) What needs internet in 13.x.**
- **Penny's Pursuit: REAL, needs internet.** The wiki says "It requires an internet connection to play". It was added in 7.9.1 and runs as scheduled events lasting one week to about a month. https://plantsvszombies.wiki.gg/wiki/Penny%27s_Pursuit
- **Piñata Party: REAL, needs internet.** The player must connect "so that day's Party is downloaded". It is a daily event. https://plantsvszombies.wiki.gg/wiki/Pi%C3%B1ata_Party
- **Arena: REAL, needs internet.** The game shows a "no internet connection" message, both before and after 7.5.1. https://plantsvszombies.wiki.gg/wiki/Arena/Gallery
- **Store: UNCONFIRMED.** Players on EA's forum say they can open the store with Wi-Fi off and spend coins and gems they already have. Real-money purchases need EA's servers. https://answers.ea.com/t5/Plants-vs-Zombies-2/No-puedo-entrar-a-la-tienda-de-Plantas-vs-Zombies-2/td-p/10483172 (search snippet only)
- **Daily quests and Thymed events: UNCONFIRMED.** I found only low-quality sites.
- **Adventure campaign offline: REAL according to secondary sources only.** https://gamerguru.blog/is-plants-vs-zombies-online-only

**4) "Coordenada bloqueada en el tiempo" ("locked coordinate in time"): REAL, but it is not about server time.** This is Penny's line for **Locked and Loaded** levels. It is story flavour, not a clock or online check.
- The game hands you a fixed set of plants, including plants you have not unlocked. https://plantsvszombies.wiki.gg/wiki/Locked_and_Loaded
- Egypt Day 11 is "the intended first" Locked and Loaded level. Penny says: "This level is a locked coordinate in time. You must take these plants to win." The preset plants are Sunflower, Wall-nut, Potato Mine, Peashooter, Bloomerang, Grave Buster and Twin Sunflower. https://plantsvszombies.wiki.gg/wiki/Ancient_Egypt_-_Day_11
- No source mentions internet or server-time dependence. Any link to server time is NOT REAL as far as the sources show, but that is not fully proven.

**5) Jalapeno in 13.x: it can only be levelled up with seed packets, not unlocked.**
- **Unlock:** Jalapeno is a premium plant that costs 100 gems since 5.9.1 (originally $2.99). The Chinese version uses 10 puzzle pieces instead. https://plantsvszombies.wiki.gg/wiki/Jalapeno_(PvZ2)
- **Not on the seed-packet unlock list:** it is listed under "Premium", not "Seed Packets". https://plantsvszombies.wiki.gg/wiki/Plants_(PvZ2)
- **Levelling:** seed packets plus coins level it up to Level 10. https://plantsvszombies.wiki.gg/wiki/Jalapeno_(PvZ2)
- **Coin purchases:** the store sells seed-packet bundles for coins. https://plantsvszombies.fandom.com/wiki/Store (search snippet only)
- **Packets collected before owning the plant: UNCONFIRMED.** No source says what happens to them.

**Note on sources:** the fandom wiki (402) and EA forums (403) blocked direct fetching, and the EA help page timed out. Claims marked "search snippet only" come from search-result text, not the pages themselves. Reddit cannot be searched with this tool.

---

Research limits: Reddit is blocked for my tools, so I have no upvote or poll numbers from it. Direct fetches of EA Forums, GameFAQs and Fandom returned 403 or 402 errors. Claims from those sites come only from search-result snippets, which is weaker evidence. The ranking below is qualitative: it counts how many separate threads, petitions and fan projects I found.

## Ranked community wishes

**1. New worlds (strongest signal)**
- No new Adventure world since Modern Day. Its parts came out on Jan 7–12 2016, Feb 16 2016 and Feb 6 2017 ([wiki.gg Modern Day](https://plantsvszombies.wiki.gg/wiki/Modern_Day)).
- Several separate EA threads ask for this, some pointing out that the Chinese version kept getting new worlds:
  - ["It's time to add more worlds"](https://forums.ea.com/discussions/plants-vs-zombies-2-en/it%E2%80%99s-time-to-add-more-worlds-in-pvz-2-/13072248)
  - ["Why PopCap and EA doesn't add new worlds"](https://forums.ea.com/discussions/plants-vs-zombies-2-en/why-popcap-and-ea-doesnt-add-new-worlds-in-pvz-2/10218331)
  - ["…new worlds and modes for us like China?"](https://forums.ea.com/discussions/plants-vs-zombies-2-en/eacan-you-go-on-adding-more-new-worlds-and-modes-for-us-for-pvz2-like-china/10252363)
  - ["Re: Will we have new worlds?"](https://forums.ea.com/discussions/plants-vs-zombies-2-en/re-will-we-have-new-worlds/10121097)
- The fan mod PvZ2 Reflourished exists to keep adding worlds after Modern Day and adds 14 of them ([search snippet of the Reflourished blog](https://reflourished.fandom.com/wiki/User_blog:FirePeaGuy/Plants_vs._Zombies_2:_Reflourished)).
- A "2025 world poll" I found is fan fiction from the pvzcc wiki, not EA. Ignore it ([pvzcc](https://pvzcc.fandom.com/wiki/Blog:Recent_posts)).

**2. Removing or softening plant levels (the pre-leveling era)**
- Leveling arrived in 5.7.1 (Jan 5 2017) ([update history](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history)).
- Level caps went from 3/4/5, to 6/9/12 in 5.9.1, to 10/15/20 in 6.6.1. Mastery (up to M200) was added in 7.0.1 ([upgrade system](https://plantsvszombies.wiki.gg/wiki/Plant_upgrade_system)).
- Complaints:
  - GameFAQs threads: ["So this plant leveling thing"](https://gamefaqs.gamespot.com/boards/717906-plants-vs-zombies-2-its-about-time/74965802), ["Why am I getting level seed packets…"](https://gamefaqs.gamespot.com/boards/717906-plants-vs-zombies-2-its-about-time/75138338).
  - An EA thread says leveling made Adventure levels trivial ([EA ideas thread](https://forums.ea.com/discussions/plants-vs-zombies-2-en/re-plants-vs-zombies-2-ideas-and-suggestion/10036000)).
  - A PvZ3 feedback thread says PvZ1 and PvZ2 worked without leveling for years ([EA PvZ3](https://forums.ea.com/discussions/plants-vs-zombies-3-discussion-en/please-remove-plant-leveling--it%E2%80%99s-way-too-much-better-ways-to-monitize-/12722057)).
- Why it was added: not documented (UNCONFIRMED). The [Fandom controversies page](https://plantsvszombies.fandom.com/wiki/Plants_vs_Zombies_Controversies) dates it to "2015", which conflicts with the 5.7.1 date of 2017.

**3. Premium plants without paying**
- Complaints say premium plants are overpriced ([GameFAQs](https://gamefaqs.gamespot.com/boards/717906-plants-vs-zombies-2-its-about-time/74096679)).
- A recent EA thread asks that free players be able to max their core plants ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/welcome-dear-dev-team--players-of-pvz-2-international-please-review-below/12234698)).
- Epic Quests (from 4.6.1) gave Gold Bloom, Electric Currant and Aloe for free. That stopped in 6.2.1 ([Epic Quest](https://plantsvszombies.wiki.gg/wiki/Epic_Quest)).
- Today 99 premium plants can be unlocked with seed packets, and Gemium plants cost 100 gems ([gem search snippet](https://plantsvszombies.wiki.gg/wiki/Gem)). So the original game already has a no-money route.

**4. Old map, gates, stars and World Keys**
- Before 1.7, each world had a branching map with Brain Buster paths behind key gates, and stars (or real money) were needed to reach the next world.
- 1.7 (Dec 11 2013) replaced this with one linear path and converted keys and stars into coins and costumes ([Version 1.7](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Version_1.7)).
- World Keys:
  - Existed from 1.7.
  - "Keysplosion" in 5.3.1 gave all of them after Ancient Egypt Day 8.
  - Replaced by per-world Keys in 8.9.1 (May 11 2021), which also changed the world order ([World Key](https://plantsvszombies.wiki.gg/wiki/World_Key), [Key](https://plantsvszombies.wiki.gg/wiki/Key), [Adventure Mode](https://plantsvszombies.wiki.gg/wiki/Adventure_Mode_(PvZ2))).
- Demand is medium and mixed:
  - A GameFAQs thread misses the old layout but not the 3-starring ([GameFAQs](https://gamefaqs.gamespot.com/boards/717906-plants-vs-zombies-2-its-about-time/72633751)).
  - An iPetitions petition has 151 signatures; which update it protests is UNCONFIRMED ([ipetitions](https://www.ipetitions.com/petition/bring-back-the-old-plants-vs-zombies-2)).
  - A fan mod restores the old map ([YouTube](https://www.youtube.com/watch?v=hK8qUrgYF98)).
- No source found asking for World Keys specifically (UNCONFIRMED).

**5. More content from the Chinese version and from PvZ1**
- EA threads ask for China-only plants, zombies and worlds ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/welcome-dear-dev-team--players-of-pvz-2-international-please-review-below/12234698)) and for PvZ1 plants such as Cattail and Cob Cannon ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/bring-the-old-plants-back/10222201)).

**6. Removed music**
- Since 6.3.1, every level plays its world's main theme. The Ultimate Battle and Demonstration Mini-game tracks are gone; no reason is given ([Music](https://plantsvszombies.wiki.gg/wiki/Music_(PvZ2))).
- An EA "WHAT DO WE WANT?" thread asks for them back ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/what-do-we-want/10134607/replies/10134729)). A change.org petition to save them has 11 signatures ([change.org](https://www.change.org/p/electronic-arts-plants-vs-zombies-2-save-ultimate-battles-and-demonstration-minigames)).

**7. Permanent store upgrades**
- The upgrades (Bonus Seed Slot, Sun, Plant Food, Shovel) were removed in 9.6.1. The Bonus Seed Slot can now be rented for 650 coins per level ([Store](https://plantsvszombies.wiki.gg/wiki/Store)). There is a request to bring it back ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/request-to-bring-back-the-bonus-seed-slot-to-the-store/12371630)).

**8. Expansion levels**
- In 7.4.1 these were moved to the Travel Log, cutting Adventure from 372 to 312 levels ([Adventure Mode](https://plantsvszombies.wiki.gg/wiki/Adventure_Mode_(PvZ2))). I found no evidence of people asking for them back (UNCONFIRMED).

## Checked: not removed in the international game
- **Zen Garden:** added 2.1.1 (Mar 27 2014) and still documented ([update history](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history), [Zen Garden](https://plantsvszombies.wiki.gg/wiki/Zen_Garden_(PvZ2))). Whether it works in 13.5.2 is UNCONFIRMED. The Chinese version only announced a PvZ1-style Zen Garden on Aug 18 2025 ([Fandom snippet](https://plantsvszombies.fandom.com/wiki/Zen_Garden_(PvZ2C))).
- **Endless Zones:** all 11 still exist ([Endless Zone](https://plantsvszombies.wiki.gg/wiki/Endless_Zone)).
- **Battlez:** added 6.6.1 and renamed Arena in 7.5.1 ([Battlez](https://plantsvszombies.wiki.gg/wiki/Battlez)).
- **Penny's Pursuit:** added 7.9.1 (Feb 7 2020) and still available ([Penny's Pursuit](https://plantsvszombies.wiki.gg/wiki/Penny%27s_Pursuit)).
- **Piñata Party:** daily since 2.2 and still there ([Piñata Party](https://plantsvszombies.wiki.gg/wiki/Pi%C3%B1ata_Party)).
- **Old Plant Food behaviour:** I found no community demand. UNCONFIRMED.

## What this means for our offline port
- **Arena:** needs a connection for matchmaking ([Arena](https://plantsvszombies.wiki.gg/wiki/Arena)).
- **Piñata Party:** downloads each day's party from the internet ([Piñata Party](https://plantsvszombies.wiki.gg/wiki/Pi%C3%B1ata_Party)).
- **Penny's Pursuit:** whether it needs a connection is UNCONFIRMED.
- **Demand for a PC version:** a Fandom petition asks for a PC port of PvZ2 ([Fandom](https://plantsvszombies.fandom.com/f/p/4400000000000145140)).

---

Findings: how other PvZ2 PC projects handle performance, offline mode, the store, mods and known bugs (as of 2026-12-12)

**Licences and targets.** None of these projects runs 13.5.2. Every game address they use is version-specific.
- SrDicov/PvZ-2-RE: MIT. Uses Dynarmic for ARM32 and AArch64. 1.6.10 and 4.5.2 "Boots to menu"; Reflourished 1.4.2 on ARM64. https://raw.githubusercontent.com/SrDicov/PvZ-2-RE/main/README.md
- ea192000/PvZ2Native: MIT, a fork of OptiJuegos (also MIT). Targets 4.5.2 and 1.6.10. Its README does not mention 6.6.1. https://raw.githubusercontent.com/ea192000/PvZ2Native/main/README.md
- The 6.6.1 support lives in the Onyxdum/PvZ2NativeWDRPC fork (MIT). It needs `libNimble.so`. Adventure mode is playable and Battlez was in testing. https://github.com/Onyxdum/PvZ2NativeWDRPC , https://github.com/Onyxdum/PvZ2NativeWDRPC/releases/tag/v1.4.0
- virgenes/sprout: MIT. Uses Dynarmic and supports 1.6.10 and 4.5.2. https://github.com/virgenes/sprout
- oenderg/Reflourished-Darwin: GPL-2.0, targets Reflourished 1.5.0. On x86-64 it uses ScarletNX (GPLv3), which recompiles ARM64 ahead of time instead of using a JIT. https://github.com/oenderg/Reflourished-Darwin , https://github.com/scarletnx/ScarletNX

**(a) Performance**
- **Memory access:**
  - PvZ2Native uses an "identity page table" over the .so memory. https://github.com/OptiJuegos/PvZ2Native
  - Sprout does fastmem through a Windows Vectored Exception Handler. https://raw.githubusercontent.com/virgenes/sprout/master/README.md
  - r-fluncapped reserves one 64 GiB block that also serves as Dynarmic's fastmem arena. https://github.com/Max1potzac/r-fluncapped/pull/1
- **libc (memcpy, memset, malloc):** every project I could check implements libc on the host, not inside the emulated CPU.
  - r-fluncapped binds imports to `svc #n; ret` thunks, and its "shims run outside the JIT". https://github.com/Max1potzac/r-fluncapped/pull/1
  - PvZ2Native and PvZ-2-RE use native modules, one per Android .so (OptiJuegos and SrDicov links above).
  - Box64 also uses host libc and libm and says this gives "surprising performance". https://github.com/ptitSeb/box64
  - I found no project that runs memcpy or memset inside the guest. UNCONFIRMED either way.
- **Caching translated code:** Reflourished-Darwin translates once on first launch and keeps the result in `<data>/translated`. https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/runtime/win/README.md
- **Measured hot spots in Reflourished-Darwin** (same runtime/win README):
  - Checking the floating-point control word (MXCSR) on every function entry took "up to half of a slow frame".
  - The News page trims about 50,000 polygons per frame. That ran at about 41 fps until they handled it on the host side, which gave 172-175 fps.
  - An 8000 Hz mouse dropped the game to 31-38 fps; it was fixed with at most one move per finger per loop. https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/docs/GAME-NOTES.md
- **Graphics in ea192000:** "speed up GL" means skipping the per-draw `glGet*`/`glGetError` checks unless `[gl] strict=1`. It also uploads ETC1 textures as ETC2 and speeds up the CPU decoder with threads. https://github.com/ea192000/PvZ2Native/commit/89947d056204319e9bad089e3296efcae836be74
- **Vsync during boot:** ea192000 turns vsync off while the loading screen is up. https://github.com/ea192000/PvZ2Native/commit/77846460caf1a3e546e9928cad1fae60b9526c85

**(b) Offline mode, server time and store**
- **Game clock (ea192000):** without a server, the engine's clock returned dates around 2030. The fix returns `time() + host_utc_offset()`. It also treats the guest `time_t` as unsigned so dates go past 2038. (77846460 link above.)
- **`force_date` (ea192000):** an offset applied to `time`, `gettimeofday`, `clock_gettime`, input timestamps and timed waits. (89947d05 link above.)
- **Events (ea192000):** the CDN is emulated from `userdata/CDN.<version>`, seeded from the OBB packages. (89947d05 link above.)
- **Store prices (ea192000):** prices showed "BUY" or blank because JNI handles ran out. The fix keeps a catalogue cached per SKU. https://github.com/ea192000/PvZ2Native/releases/tag/v2026.10.16
- **`emulate_iap` (ea192000):** this option makes purchases free. That conflicts with our "no fake purchases" rule, so we should not copy it. (README link above.)
- **PvZ-2-RE** lists "Billing and store verification mocks". This also conflicts with our rule. (SrDicov README link above.)
- **CDN `Date` header (Reflourished-Darwin):** the `Date` is required. Without it, "timed content [is] unavailable". When offline they use the device clock in UTC. (GAME-NOTES link above.)

**(c) Mods**
- All the Dynarmic projects read the original `.obb` (RSB/RSG) through a virtual filesystem.
- ea192000 lets `config.ini` point to a different OBB file.
- That PvZ-2-RE has real "mod overlays" is UNCONFIRMED: the claim came from the fetch tool's summary, not a verified quote.
- Reflourished-Darwin bakes the mod's 453 inline hooks in when it builds. https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/docs/ARCHITECTURE.md

**(d) Known bugs relevant to freezes** (all in the Reflourished-Darwin GAME-NOTES link above unless stated):
- **Crash as a level starts:** the game writes 1 byte past a 664-byte `PopAnimRig` when Holiday Mashup levels begin. The Windows heap then corrupts and closes the game (0xc0000374). Their fix rounds malloc to Android-like size classes: 16-byte steps up to 128, four classes per doubling up to 64 KiB, whole pages after that.
- **Startup hang:** `Resources_GetAssetFileSize` must return -1 for a missing asset. Returning 0 "hangs start-up".
- **Resize crash:** changing the window size during startup crashes the game.
- **Key plus click:** a key and a click in the same frame can crash.
- **Quest freeze (ea192000):** at an epic-quest finale, two reward screens overlap and an orphaned one "swallows every click". https://github.com/ea192000/PvZ2Native/commit/c86dd8a0c3157b21ccaa58ed0a4b6296ea5ea1a3
- **Store freeze (ea192000):** "buying with purchases disabled no longer freezes the game". (v2026.10.16 link above.)
- I found no public report of a generic "level freezes at start" in the Dynarmic ports. UNCONFIRMED.

**General Dynarmic advice for many small host calls**
- **Avoid halting on every call:**
  - Vita3K's `CallSVC` calls `HaltExecution(HALT_IMPORT)` on every import. https://github.com/Vita3K/Vita3K/blob/master/vita3k/cpu/src/dynarmic_cpu.cpp
  - touchHLE also halts, saves registers and resumes. https://hikari.noyu.me/blog/2023-04-13-touchhle-in-depth-1-function-calls.html
  - Azahar (Citra) runs the SVC directly inside the callback without halting: `svc_context.CallSVC(swi)`. https://github.com/azahar-emu/azahar/blob/master/src/core/arm/dynarmic/arm_dynarmic.cpp
- **Dynarmic config** (https://raw.githubusercontent.com/lioncash/dynarmic/master/src/dynarmic/interface/A32/config.h):
  - A `nullptr` page-table entry sends that access through the slow MemoryRead/Write callbacks.
  - `enable_cycle_counting=false` means "AddTicks and GetTicksRemaining are never called".
  - `code_cache_size` can be up to about 2 GiB on an x64 host.
  - `fastmem_pointer` points to a 4 GB arena.
- **Safe optimisation flags:** `BlockLinking`, `ReturnStackBuffer` and `FastDispatch` avoid dispatcher lookups. https://raw.githubusercontent.com/lioncash/dynarmic/master/src/dynarmic/interface/optimization_flags.h
- **Callbacks with a mutex are very slow:** in Vita3K, guest memory reached through a callback, a global mutex and a `std::map` used about 95% of the thread. Switching to a flat page table went from about 11 s to about 1 s of host time per emulated second. That PR was still open. https://github.com/Vita3K/Vita3K/pull/4246
- **Fastmem helps a lot:** touchHLE saw a "dramatic effect", and its next step was to profile the hot code. https://github.com/touchHLE/touchHLE/issues/39
- **Eden:** "Ignore global monitor" can speed up code with many locks but "can cause deadlocks". https://github.com/eden-emulator/mirror/blob/master/docs/user/Settings.md
- yuzu's fastmem gain of 15-60% is UNCONFIRMED: it comes from a search snippet and the page did not load. https://yuzu-emu.org/entry/yuzu-progress-report-jun-2021/

---

# Investigación PvZ2 PC Native: qué es real, qué pide la gente y qué podemos hacer (12-12-2026)

> **Sobre las fuentes:** no pude consultar Reddit. EA Forums, GameFAQs y Fandom bloquearon la lectura directa (errores 403/402) y la página de ayuda de EA no cargó. Lo que viene de esos sitios sale solo del texto de los resultados de búsqueda, y lo marco como "(solo fragmento de búsqueda)". El ranking de la comunidad no se basa en votos. Cuenta cuántos hilos, peticiones y mods distintos encontré.

---

## 1. Resumen en 10 líneas

1. Las llaves son reales, pero hubo tres sistemas: llaves de puerta (hasta la 1.7, dic. 2013), World Keys (de la 1.7 a la 8.9.1) y llaves por mundo (desde la 8.9.1, mayo 2021, hasta hoy).
2. Tu "segundo sistema" es la época de las World Keys. Ninguna fuente muestra a un Gargantuar soltando una llave como objeto: la llave era el premio por ganar la batalla.
3. La "coordenada bloqueada en el tiempo" es real. Es la frase de Penny en los niveles Locked and Loaded (te da plantas fijas). No es un reloj ni una comprobación por internet.
4. El Jalapeño no se desbloquea con semillas. Es premium y cuesta 100 gemas desde la 5.9.1. Los paquetes de semillas solo le suben de nivel.
5. El "mundo del rayo" es, casi seguro, el portal eléctrico que hay después de Modern Day. No tiene niveles y es el sitio natural para un mundo nuevo. No está confirmado que se pueda convertir en mundo solo con datos en 13.5.2.
6. Según la wiki, Piñata Party, Penny's Pursuit y Arena necesitan internet. Si la tienda y las misiones diarias funcionan sin wifi está SIN CONFIRMAR.
7. Lo que más pide la comunidad: mundos nuevos (no sale ninguno desde Modern Day, 2016-2017), quitar o suavizar los niveles de plantas y conseguir plantas premium sin pagar.
8. Un mundo nuevo se puede hacer como mod de datos: mapa, niveles y plantas que reutilicen comportamientos que ya existen en el juego. Repartiríamos solo nuestros cambios y nuestro arte.
9. Rendimiento: otros proyectos coinciden en tres cosas. Acceso rápido a memoria, funciones básicas (libc) ejecutadas en el propio PC y no parar la CPU emulada en cada llamada. También hay cuelgues conocidos que conviene buscar en el nuestro.
10. Quedan decisiones tuyas: eventos online, reloj del juego, niveles de plantas, perfiles y licencias de las herramientas (sección 6).

---

## 2. Tabla "Real o inventado"

Los nombres de plantas y niveles van en inglés, igual que en la wiki.

| Lo que se dice | Veredicto | Versiones | Fuente |
|---|---|---|---|
| **Llaves de puerta.** Cualquier zombi tenía alrededor de un 1% de probabilidad de soltar una llave, sin importar su vida o velocidad. El Treasure Yeti y las Piñata Parties también daban llaves. Una puerta pedía de 3 a 5 llaves (solo 1 en Special Delivery de Egipto y en Bronze Matrix de Kongfu, versión china) y abría mejoras, plantas o caminos Brain Buster. | REAL | Antes de 1.7 | [wiki.gg Key](https://plantsvszombies.wiki.gg/wiki/Key) |
| Esas llaves desaparecen: cada llave se convierte en 1.000 monedas, se quitan también las estrellas y las puertas, y el mapa con ramas pasa a ser un camino único. | REAL | 1.7 (11 dic 2013) | [Version 1.7](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Version_1.7), [Update history](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history), [Android Police](https://www.androidpolice.com/2013/12/11/plants-vs-zombies-2-gets-a-massive-update-with-turbo-mode-a-new-world-gigantic-zombies-and-no-more-stars-or-gates/) |
| **World Keys** (tu "segundo sistema"). Sustituyen a las estrellas para abrir mundos. Ganar la batalla del Gargantuar del Día 8 daba una. | REAL | De 1.7 a 8.9.1 (la del Día 8: de 1.7 a 5.2.1) | [wiki.gg World Key](https://plantsvszombies.wiki.gg/wiki/World_Key) |
| Se quita la estatua del Gargantuar con la llave en todos los mundos menos Egipto. | REAL | 5.1.1 | [wiki.gg World Key](https://plantsvszombies.wiki.gg/wiki/World_Key) |
| Llave gratis por ganar Egipto Día 2. | REAL | De 3.5.1 a 5.3.1 | [wiki.gg World Key](https://plantsvszombies.wiki.gg/wiki/World_Key) |
| "Keysplosion": tras Egipto Día 8 te dan todas las World Keys, en una cadena de 10. | REAL. El detalle de las 10 llaves sale solo de un fragmento de búsqueda. | 5.3.1 | [wiki.gg World Key](https://plantsvszombies.wiki.gg/wiki/World_Key), [Fandom World Key](https://plantsvszombies.fandom.com/wiki/World_Key) |
| **Llaves por mundo** (el sistema actual). Egipto Día 6 da la llave de Pirate Seas. El resto se consigue ganando a Dr. Zomboss en el mundo anterior. Además cambió el orden de los mundos. | REAL | 8.9.1 (prueba el 11 may 2021, mundial el 17 may 2021) hasta hoy | [wiki.gg Key](https://plantsvszombies.wiki.gg/wiki/Key), [Update history](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history), [Adventure Mode](https://plantsvszombies.wiki.gg/wiki/Adventure_Mode_(PvZ2)) |
| Un Gargantuar o un jefe "suelta" una llave como objeto. | NO REAL según las fuentes. Los Gargantuar llegaron en la 1.7, cuando los zombis ya no soltaban llaves. Sus batallas *premiaban* con una World Key, y desde la 8.9.1 los niveles de Zomboss premian con una llave. | — | [Version 1.7](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Version_1.7), [wiki.gg Key](https://plantsvszombies.wiki.gg/wiki/Key) |
| La gente pide recuperar las World Keys en concreto. | SIN CONFIRMAR: no encontré ninguna petición así. | — | — |
| **Guardado local** en `files/No_Backup/pp.dat`, dentro de `Android/data/com.ea.game.pvz2_row` (`pvz2_na` en la versión norteamericana). | REAL | Android | [Backup guide](https://plantsvszombies.wiki.gg/wiki/Backup_guide) |
| **Guardado en la nube**, solo vinculando una cuenta de EA, Google o iCloud. Soporte de EA no puede recuperar el progreso perdido. | REAL (solo fragmento de búsqueda) | — | [EA Help](https://help.ea.com/en/articles/plants-vs-zombies/plants-vs-zombies-2/save-your-pvz2-progress-with-icloud-and-google/) |
| **Varios perfiles locales.** Las versiones antiguas tenían un botón "crear perfil" y la 7.0.1 ya no. Desde entonces, un perfil nuevo solo aparece reinstalando o borrando datos, y sale en un selector después de sincronizar con la nube. | EN PARTE REAL (solo en versiones antiguas). El detalle está SIN CONFIRMAR (solo fragmento de búsqueda). | Antes de 7.0.1 | [EA Answers](https://answers.ea.com/t5/Plants-vs-Zombies-2/Multiple-profiles/m-p/7333754) |
| Cómo guarda la 13.x sin conexión. | SIN CONFIRMAR | 13.x | — |
| **Penny's Pursuit** necesita internet. Son eventos programados que duran entre una semana y un mes aproximadamente. | REAL: la wiki dice que pide conexión para jugar. | Desde 7.9.1 (7 feb 2020) | [Penny's Pursuit](https://plantsvszombies.wiki.gg/wiki/Penny%27s_Pursuit) |
| **Piñata Party** necesita internet para descargar la fiesta de cada día. | REAL | Diaria desde 2.2 | [Piñata Party](https://plantsvszombies.wiki.gg/wiki/Pi%C3%B1ata_Party) |
| **Arena** (antes Battlez) necesita internet para el emparejamiento y muestra un aviso de "sin conexión". | REAL | Battlez en 6.6.1, Arena desde 7.5.1 | [Arena/Gallery](https://plantsvszombies.wiki.gg/wiki/Arena/Gallery), [Arena](https://plantsvszombies.wiki.gg/wiki/Arena), [Battlez](https://plantsvszombies.wiki.gg/wiki/Battlez) |
| **Tienda sin wifi.** Jugadores dicen que se abre y que se pueden gastar las monedas y gemas que ya tienes. Las compras con dinero real necesitan los servidores de EA. | SIN CONFIRMAR (solo fragmento de un foro) | — | [EA Answers (ES)](https://answers.ea.com/t5/Plants-vs-Zombies-2/No-puedo-entrar-a-la-tienda-de-Plantas-vs-Zombies-2/td-p/10483172) |
| Misiones diarias y eventos Thymed sin conexión. | SIN CONFIRMAR (solo encontré webs de poca calidad) | — | — |
| Modo Aventura sin conexión. | REAL, pero solo según una fuente secundaria | — | [gamerguru](https://gamerguru.blog/is-plants-vs-zombies-online-only) |
| **"Coordenada bloqueada en el tiempo".** Es la frase de Penny en Egipto Día 11, el primer nivel Locked and Loaded: "This level is a locked coordinate in time." El nivel te obliga a usar unas plantas fijas, aunque no las tengas desbloqueadas: Sunflower, Wall-nut, Potato Mine, Peashooter, Bloomerang, Grave Buster y Twin Sunflower. | REAL. Es parte de la historia, no un reloj. | Egipto Día 11 | [Locked and Loaded](https://plantsvszombies.wiki.gg/wiki/Locked_and_Loaded), [Ancient Egypt - Day 11](https://plantsvszombies.wiki.gg/wiki/Ancient_Egypt_-_Day_11) |
| Esa frase depende de la hora del servidor o de internet. | NO REAL según las fuentes, que no lo mencionan. No está probado al 100%. | — | Las mismas dos de arriba |
| **El Jalapeño se desbloquea con paquetes de semillas.** | NO REAL. Es premium: cuesta 100 gemas desde la 5.9.1 (al principio, 2,99 $). Está en la lista "Premium", no en "Seed Packets". En la versión china se consigue con 10 piezas de puzle. | 5.9.1 en adelante | [Jalapeno (PvZ2)](https://plantsvszombies.wiki.gg/wiki/Jalapeno_(PvZ2)), [Plants (PvZ2)](https://plantsvszombies.wiki.gg/wiki/Plants_(PvZ2)) |
| El Jalapeño sube de nivel con paquetes de semillas y monedas, hasta el nivel 10. | REAL | — | [Jalapeno (PvZ2)](https://plantsvszombies.wiki.gg/wiki/Jalapeno_(PvZ2)) |
| La tienda vende lotes de paquetes de semillas por monedas. | REAL (solo fragmento de búsqueda) | — | [Fandom Store](https://plantsvszombies.fandom.com/wiki/Store) |
| Qué pasa con los paquetes de Jalapeño conseguidos antes de tener la planta. | SIN CONFIRMAR | — | — |
| 99 plantas premium se pueden desbloquear con paquetes de semillas, y las Gemium cuestan 100 gemas. | REAL (solo fragmento de búsqueda) | Actual | [Gem](https://plantsvszombies.wiki.gg/wiki/Gem) |
| **"El mundo del rayo".** Casi seguro es el portal o vórtice eléctrico que hay después de Modern Day, el mundo 11 y último. Si lo tocas, tiembla y echa chispas. No tiene niveles. | REAL como portal. NO es un mundo. | Mapa actual | [Adventure Mode](https://plantsvszombies.wiki.gg/wiki/Adventure_Mode_(PvZ2)), [Modern Day](https://plantsvszombies.wiki.gg/wiki/Modern_Day) |
| Convertir ese portal en un mundo de verdad solo editando datos en 13.5.2. | SIN CONFIRMAR | 13.5.2 | — |
| El Zen Garden sigue en el juego. | REAL: se añadió en la 2.1.1 (27 mar 2014) y sigue documentado. Que funcione en 13.5.2 está SIN CONFIRMAR. | — | [Update history](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history), [Zen Garden](https://plantsvszombies.wiki.gg/wiki/Zen_Garden_(PvZ2)) |
| Las 11 Endless Zones siguen en el juego. | REAL | — | [Endless Zone](https://plantsvszombies.wiki.gg/wiki/Endless_Zone) |

---

## 3. Lo que más pide la comunidad, y qué podríamos hacer

### Ranking (de más a menos señales encontradas)

**1. Mundos nuevos (la petición más fuerte).**
- No ha salido ningún mundo de Aventura desde Modern Day. Sus partes salieron del 7 al 12 de enero de 2016, el 16 de febrero de 2016 y el 6 de febrero de 2017 ([Modern Day](https://plantsvszombies.wiki.gg/wiki/Modern_Day)).
- Hay varios hilos en los foros de EA. Algunos recuerdan que la versión china sí recibió mundos nuevos:
  - [It's time to add more worlds](https://forums.ea.com/discussions/plants-vs-zombies-2-en/it%E2%80%99s-time-to-add-more-worlds-in-pvz-2-/13072248)
  - [Why PopCap and EA doesn't add new worlds](https://forums.ea.com/discussions/plants-vs-zombies-2-en/why-popcap-and-ea-doesnt-add-new-worlds-in-pvz-2/10218331)
  - […like China?](https://forums.ea.com/discussions/plants-vs-zombies-2-en/eacan-you-go-on-adding-more-new-worlds-and-modes-for-us-for-pvz2-like-china/10252363)
  - [Will we have new worlds?](https://forums.ea.com/discussions/plants-vs-zombies-2-en/re-will-we-have-new-worlds/10121097)
- El mod de fans Reflourished existe precisamente para seguir añadiendo mundos después de Modern Day, y añade 14 (solo fragmento de búsqueda: [blog de Reflourished](https://reflourished.fandom.com/wiki/User_blog:FirePeaGuy/Plants_vs._Zombies_2:_Reflourished)).
- La "encuesta de mundos 2025" que circula es ficción de fans, no de EA, así que no cuenta ([pvzcc](https://pvzcc.fandom.com/wiki/Blog:Recent_posts)).

**2. Quitar o suavizar los niveles de plantas.**
- Los niveles llegaron en la 5.7.1 (5 ene 2017) ([Update history](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history)).
- Los topes de nivel subieron así ([Plant upgrade system](https://plantsvszombies.wiki.gg/wiki/Plant_upgrade_system)):
  - primero 3/4/5;
  - 6/9/12 en la 5.9.1;
  - 10/15/20 en la 6.6.1;
  - y la maestría, hasta M200, en la 7.0.1.
- Quejas:
  - Hilos de GameFAQs: [So this plant leveling thing](https://gamefaqs.gamespot.com/boards/717906-plants-vs-zombies-2-its-about-time/74965802) y [Why am I getting level seed packets…](https://gamefaqs.gamespot.com/boards/717906-plants-vs-zombies-2-its-about-time/75138338).
  - Un hilo de EA dice que los niveles hicieron la Aventura demasiado fácil ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/re-plants-vs-zombies-2-ideas-and-suggestion/10036000)).
  - Otro hilo, de PvZ3, recuerda que PvZ1 y PvZ2 funcionaron años sin niveles ([EA PvZ3](https://forums.ea.com/discussions/plants-vs-zombies-3-discussion-en/please-remove-plant-leveling--it%E2%80%99s-way-too-much-better-ways-to-monitize-/12722057)).
- Por qué se añadieron: SIN CONFIRMAR. La página de [controversias de Fandom](https://plantsvszombies.fandom.com/wiki/Plants_vs_Zombies_Controversies) lo fecha en "2015", lo que choca con la 5.7.1 de 2017.

**3. Plantas premium sin pagar.**
- Hay quejas de que son caras ([GameFAQs](https://gamefaqs.gamespot.com/boards/717906-plants-vs-zombies-2-its-about-time/74096679)), y piden que los jugadores gratis puedan subir al máximo sus plantas básicas ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/welcome-dear-dev-team--players-of-pvz-2-international-please-review-below/12234698)).
- Las Epic Quests (desde la 4.6.1) regalaban Gold Bloom, Electric Currant y Aloe, pero eso terminó en la 6.2.1 ([Epic Quest](https://plantsvszombies.wiki.gg/wiki/Epic_Quest)).
- Hoy el juego original ya ofrece un camino sin dinero: 99 premium con paquetes de semillas y las Gemium por 100 gemas ([Gem](https://plantsvszombies.wiki.gg/wiki/Gem), solo fragmento de búsqueda).

**4. El mapa antiguo, con puertas, estrellas y llaves.**
- La demanda es media y con opiniones mezcladas. Un hilo echa de menos el mapa antiguo, pero no tener que sacar 3 estrellas en todo ([GameFAQs](https://gamefaqs.gamespot.com/boards/717906-plants-vs-zombies-2-its-about-time/72633751)).
- Hay una petición con 151 firmas; contra qué actualización protesta está SIN CONFIRMAR ([iPetitions](https://www.ipetitions.com/petition/bring-back-the-old-plants-vs-zombies-2)).
- Ya existe un mod de fans que devuelve el mapa antiguo ([YouTube](https://www.youtube.com/watch?v=hK8qUrgYF98)).
- No encontré a nadie que pida las World Keys en concreto (SIN CONFIRMAR).

**5. Contenido de la versión china y de PvZ1.**
- Piden plantas, zombis y mundos que solo existen en la versión china ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/welcome-dear-dev-team--players-of-pvz-2-international-please-review-below/12234698)).
- También piden plantas de PvZ1 como Cattail o Cob Cannon ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/bring-the-old-plants-back/10222201)).

**6. Música que se quitó.**
- Desde la 6.3.1 cada nivel usa el tema principal de su mundo. Desaparecieron las pistas Ultimate Battle y Demonstration Mini-game, sin explicación ([Music](https://plantsvszombies.wiki.gg/wiki/Music_(PvZ2))).
- Las piden en un hilo de EA ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/what-do-we-want/10134607/replies/10134729)) y en una petición con 11 firmas ([change.org](https://www.change.org/p/electronic-arts-plants-vs-zombies-2-save-ultimate-battles-and-demonstration-minigames)).

**7. Mejoras permanentes de la tienda.**
- Bonus Seed Slot, Sun, Plant Food y Shovel se quitaron en la 9.6.1. El hueco extra de semilla ahora se alquila por 650 monedas en cada nivel ([Store](https://plantsvszombies.wiki.gg/wiki/Store)).
- Hay una petición para que vuelva ([EA](https://forums.ea.com/discussions/plants-vs-zombies-2-en/request-to-bring-back-the-bonus-seed-slot-to-the-store/12371630)).

**8. Niveles de expansión.**
- En la 7.4.1 pasaron al Travel Log, y la Aventura bajó de 372 a 312 niveles ([Adventure Mode](https://plantsvszombies.wiki.gg/wiki/Adventure_Mode_(PvZ2))).
- No encontré a nadie pidiendo que vuelvan (SIN CONFIRMAR).

**Extra: versión para PC.** Hay una petición en Fandom para portar PvZ2 a PC ([Fandom](https://plantsvszombies.fandom.com/f/p/4400000000000145140)). Es justo lo que hacemos.

**Cosas que NO se han quitado en la versión internacional:**
- Zen Garden, Endless Zones, Penny's Pursuit y Piñata Party (fuentes en la tabla de la sección 2).
- Battlez, que ahora se llama Arena ([Battlez](https://plantsvszombies.wiki.gg/wiki/Battlez)).
- Sobre el comportamiento antiguo del Plant Food no encontré peticiones (SIN CONFIRMAR).

### Qué podríamos hacer nosotros

Esfuerzo: S = pequeño, M = medio, L = grande. Son estimaciones nuestras, no de las fuentes. Todo lo nuevo iría como opción que se puede apagar, con un modo "original" por defecto.

| Petición | Qué haríamos y cómo | Esfuerzo | ¿Cumple las reglas? |
|---|---|---|---|
| Mundos nuevos | Un mundo creado por nosotros como mod de datos en la carpeta `mods`, colgado del portal eléctrico (pasos en la sección 4). | L | **Sí**, si es opcional, aplica solo nuestros cambios y nuestro arte sobre la copia del usuario y no incluye archivos de EA. |
| Menos niveles de plantas | Un mod opcional "modo clásico" que cambie los archivos de niveles de plantas. Son archivos separados ([PvZ2-Helper-Functions](https://github.com/stuff26/PvZ2-Helper-Functions-2.0)). SIN CONFIRMAR que baste con cambiar datos en 13.5.2. | M | **Dudoso. Decides tú.** No finge compras y funciona sin conexión, pero cambia un avance que el juego vende con gemas y paquetes. |
| Premium sin pagar | NO desbloquearlas gratis. En su lugar, comprobar que los caminos originales (paquetes de semillas, gemas ganadas jugando) funcionan sin conexión. | S (solo comprobar) | Desbloquear gratis: **No** (sería como falsear compras). Usar el camino original: **Sí**. |
| Mapa antiguo, puertas y llaves | Un "modo 2013" opcional que copie el comportamiento documentado ([Key](https://plantsvszombies.wiki.gg/wiki/Key), [Version 1.7](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Version_1.7)). Como la 13.5.2 ya no lo tiene, seguramente necesite código nuestro (inferencia). | L | **Sí**, si es opcional y copia el original. Es lo que dice FUNCIONES_DESEADAS. |
| Plantas de PvZ1 o de la versión china | Plantas nuevas como mod que reutilicen comportamientos que ya existen en el juego, con arte nuestro. | L | **Sí** con arte propio. **No** si metemos arte o archivos de la versión china o de PvZ1. |
| Música quitada | Una opción para volver a poner Ultimate Battle y Demonstration, solo si esas pistas siguen dentro del paquete 13.5.2 del usuario (SIN CONFIRMAR). | M | **Sí** si el audio sale de la copia del usuario. **No** podemos incluirlo nosotros. |
| Mejoras permanentes de tienda | Una opción que las vuelva a ofrecer pagando solo con monedas del juego. Probablemente necesite código (SIN CONFIRMAR). | M-L | **Sí, si** es opcional y solo usa moneda del juego. |
| Niveles de expansión | Nada por ahora: no hay demanda. | — | — |

---

## 4. Cómo hacer un mundo nuevo y plantas propias como mod

### Dónde ponerlo

Al final del mapa, en el portal eléctrico que hay después de Modern Day ([Adventure Mode](https://plantsvszombies.wiki.gg/wiki/Adventure_Mode_(PvZ2)), [Modern Day](https://plantsvszombies.wiki.gg/wiki/Modern_Day)). Que funcione solo con datos en 13.5.2 está SIN CONFIRMAR, así que es lo primero que hay que probar.

### Cómo están guardados los datos del juego

- **RSB y RSG.** El RSB es el paquete grande y agrupa los archivos por resolución y región. En PvZ2 el RSG nunca va suelto: siempre está dentro del RSB ([Modding Guide](https://github.com/apples1949/PvZ2ModdingGuide/blob/master/document/english.md)).
- **RTON.** Es el formato binario de datos del juego, que se convierte a JSON y de vuelta. Algunos archivos terminan en `.json` pero por dentro son RTON (misma guía).
- **PTX.** Son las texturas. El archivo solo guarda los píxeles; el tamaño y el formato están dentro del RSB (misma guía).
- **`resources.rton`.** Dice cómo se recortan y se llaman los sprites. Al añadir recursos nuevos hay que mantener actualizado `__MANIFESTGROUP__/PROPERTIES/RESOURCES.RTON`, y los IDs nuevos van después del `slot_count` original ([Ed1th's PvZ Toolkit](https://github.com/LambdaEd1th/ed1ths-pvz-toolkit)).
- **PAM.** Son las animaciones. Se pasan de PAM a JSON y otra vez a PAM, o de PAM a XFL para editarlas con Adobe Animate. En ese caso hay que copiar los sprites a `LIBRARY/media` ([Modding Guide](https://github.com/apples1949/PvZ2ModdingGuide/blob/master/document/english.md)).

### Pasos concretos

1. **Abrir una copia de trabajo.** Copiar el paquete del usuario (nunca el original, y nunca dentro de Git) y desempaquetar el RSB con una herramienta externa (lista más abajo).
2. **Pasar los datos a JSON.** Convertir los RTON que vamos a tocar.
3. **Añadir el mundo al mapa.**
   - El mundo nuevo se añade a la lista `packages/worldmaplist.json`, y su mapa va en `worlds/<nombre>/worldmap.json`.
   - El proceso: editar, renombrar a `worldmap.json`, volver a RTON, sustituirlo en la carpeta desempaquetada y reempaquetar ([PvZ2-Worldmap-Editor](https://github.com/Temperedscarf9/PvZ2-Worldmap-Editor)).
   - Ese editor dice soportar las versiones internacionales 1.4-1.6 y 6.x en adelante. Con 13.5.2 está SIN CONFIRMAR.
4. **Crear los niveles.**
   - Son JSON con objetos como `LevelDefinition`, `WaveManagerModuleProperties` y `WaveManagerProperties`, unidos por referencias como `RTID(Wave1@CurrentLevel)`.
   - Se pueden hacer con [ELM Studio](https://github.com/apples1949/elm-studio). Hay un ejemplo de nivel en [pvsz2.ru](https://en.pvsz2.ru/level/329).
5. **Crear las plantas.**
   - `PlantTypes` apunta al arte, el sonido, la animación, el fondo del almanaque y el grupo de propiedades. `PlantProperties` guarda coste de sol, vida, recarga, etc. Los niveles de la planta y el almanaque van en archivos aparte ([PvZ2-Helper-Functions](https://github.com/stuff26/PvZ2-Helper-Functions-2.0)).
   - Cada entrada tiene `aliases`, `objclass` y `objdata` (solo resultado de búsqueda: [nombres internos](https://ernestoam.fandom.com/wiki/Plants_vs._Zombies_2_Internal_Names/Plants)).
   - **Límite importante:** con solo datos, la planta tiene que reutilizar un comportamiento que ya exista en `libPVZ2.so`. Un comportamiento de verdad nuevo necesita código nativo ([Modding Guide](https://github.com/apples1949/PvZ2ModdingGuide/blob/master/document/english.md)). Para eso existe [PvZ2-Modding-SDK](https://github.com/BlazeyLol/PvZ2-Modding-SDK) (MIT), pero aún está en desarrollo.
6. **Arte y animaciones propias.** Texturas PTX con sus IDs nuevos después de `slot_count`, y animaciones PAM editadas vía XFL. Todo dibujado por nosotros.
7. **Empaquetar como mod.**
   - Dentro de la carpeta `mods` va solo lo nuestro: diferencias en JSON y arte propio.
   - El motor lo aplica al arrancar sobre la copia del usuario.
   - Los mods de fans que hay ahora reparten el APK u OBB entero, y eso es redistribuir archivos de EA. Nosotros no lo haremos (coincide con AGENTS.md).
8. **Probar sin arriesgar la partida.** Hacer copia de seguridad del guardado antes de probar un mod (recomendación nuestra) y documentar el resultado de la prueba.

### Herramientas y licencias

| Herramienta | Para qué sirve | Licencia |
|---|---|---|
| [Sen](https://github.com/harumazzz/Sen.Environment) ([web](https://harumazzz.github.io/Sen.Environment/)) | Herramienta "todo en uno" para modear PvZ2 | El repositorio dice GPL-3.0, pero el código ya no es abierto |
| [Twinning / TwinStar ToolKit](https://github.com/twinkles-twinstar/TwinStar.ToolKit) | Paquetes y formatos; funciona en Windows, Linux, macOS, Android e iPhone | GPL v3 |
| [Ed1th's PvZ Toolkit](https://github.com/LambdaEd1th/ed1ths-pvz-toolkit) | RSB/RSG, RTON, PAM, PTX, WEM, BNK y más (en Rust) | AGPL-3.0 o posterior |
| [PyVZ2 / OBBEdit](https://github.com/nineteendo/pyvz2/blob/main/README.md) | Desempaquetar y parchear RSB/OBB | GPL-3.0 |
| [ELM Studio](https://github.com/apples1949/elm-studio) | Editor de niveles (JSON; RTON experimental) | GPL-3.0 o posterior |
| [PvZ2-Helper-Functions-2.0](https://github.com/stuff26/PvZ2-Helper-Functions-2.0) | Revisar plantas, coordenadas del mapa, niveles y XFL | MIT |
| [PvZ2-Worldmap-Editor](https://github.com/Temperedscarf9/PvZ2-Worldmap-Editor) | Editor visual del mapa | SIN CONFIRMAR |
| [PvZ2-Modding-SDK](https://github.com/BlazeyLol/PvZ2-Modding-SDK) | Enganchar código propio (en desarrollo) | MIT |
| [Gekota](https://github.com/jiangnangame/Gekota), [pam-viewer](https://github.com/LambdaEd1th/pam-viewer) | Animaciones PAM | SIN CONFIRMAR |

El código GPL o AGPL no se puede meter dentro de nuestro launcher salvo que nuestra licencia sea compatible. Hay dos formas de evitarlo: llamar a esas herramientas como programas separados, o escribir nuestro propio lector a partir de la documentación. Esto es una interpretación nuestra, no consejo legal.

### Proyectos de fans para inspirarse (sin copiar sus diseños)

- **[Reflourished](https://en.pvsz2.ru/mod/2)** ([TV Tropes](https://tvtropes.org/pmwiki/pmwiki.php/VideoGame/PlantsVsZombies2Reflourished)). Su idea es "¿y si PvZ2 no hubiera acabado en Modern Day?".
  - Mundos: Caliginous Carnival, Hypothermic Hollows, Meteor Z y Steam Ages, más los Epic Realms Fairytale Forest y Lunar Rainbow Market.
  - Se instala como APK que descarga su OBB al abrirse por primera vez. La versión base que usa está SIN CONFIRMAR.
- **[AltverZ](https://en.pvsz2.ru/mod/1)**. Está hecho sobre PvZ2 9.6, con un mundo propio, Crimson Front, y un Dark Ages rehecho.
- **[ECLISE](https://tvtropes.org/pmwiki/pmwiki.php/VideoGame/PlantsvsZombies2ECLISE)**. Quita las microtransacciones y añade rangos de plantas y niveles más difíciles. Terminó en mayo de 2023 y continúa como [Solstice](https://eclisesolstice.miraheze.org/wiki/Main_Page).

### Riesgos

- **Compatibilidad con 13.5.2.** Casi todas las herramientas están probadas en otras versiones, así que con 13.5.2 está SIN CONFIRMAR.
- **Bloqueos ocultos.** Abrir mundos, las llaves y el progreso podrían depender también de marcas guardadas en la partida o en el servidor (SIN CONFIRMAR).
- **Comportamientos nuevos.** Una planta con un comportamiento nuevo necesita código nativo: mucho más trabajo y más riesgo de cuelgues.
- **Riesgo legal.** Los [términos de EA](https://tos.ea.com/legalapp/webterms/US/en/PC/09042012) prohíben repartir, copiar o hacer obras derivadas de su contenido sin permiso. Repartir solo nuestros cambios y nuestro arte reduce el riesgo, pero no lo elimina (lectura nuestra).
- **Guías equivocadas.** Las guías "GP-Next" de pvzge.com son para Gardendless, un remake web de fans, y no sirven para el juego original ([pvzge](https://pvzge.com/en/guide/mod/gp-next-worldmap)).

---

## 5. Rendimiento y fallos: ideas de otros proyectos

Antes de nada, dos avisos:
- **Ninguno de estos proyectos ejecuta la 13.5.2**, y las direcciones de memoria que usan solo valen para su versión. Lo que podemos aprovechar son las ideas, no las direcciones.
- **Licencias:**
  - Con licencia MIT (permiten reutilizar código manteniendo el aviso de autoría):
    - [PvZ-2-RE](https://raw.githubusercontent.com/SrDicov/PvZ-2-RE/main/README.md): 1.6.10 y 4.5.2, más Reflourished 1.4.2 en ARM64.
    - [ea192000/PvZ2Native](https://raw.githubusercontent.com/ea192000/PvZ2Native/main/README.md), que es un fork de [OptiJuegos](https://github.com/OptiJuegos/PvZ2Native): 4.5.2 y 1.6.10.
    - [Onyxdum/PvZ2NativeWDRPC](https://github.com/Onyxdum/PvZ2NativeWDRPC): 6.6.1, necesita `libNimble.so`; según su [v1.4.0](https://github.com/Onyxdum/PvZ2NativeWDRPC/releases/tag/v1.4.0), la Aventura se puede jugar y Battlez estaba en pruebas.
    - [sprout](https://github.com/virgenes/sprout): 1.6.10 y 4.5.2.
  - Con licencias GPL (cuidado al reutilizar código):
    - [Reflourished-Darwin](https://github.com/oenderg/Reflourished-Darwin) es GPL-2.0.
    - [ScarletNX](https://github.com/scarletnx/ScarletNX), que usa Reflourished-Darwin en x86-64, es GPLv3.

### Velocidad del motor (Dynarmic)

1. **Acceso rápido a memoria.** Es la mejora más repetida.
   - PvZ2Native usa una tabla de páginas "identidad" sobre la memoria del .so ([OptiJuegos](https://github.com/OptiJuegos/PvZ2Native)).
   - Sprout hace "fastmem" con un manejador de excepciones de Windows ([sprout README](https://raw.githubusercontent.com/virgenes/sprout/master/README.md)).
   - r-fluncapped reserva un bloque de 64 GiB que también usa Dynarmic como zona fastmem ([r-fluncapped PR](https://github.com/Max1potzac/r-fluncapped/pull/1)).
   - En Vita3K, la memoria a través de callbacks con un mutex global y un `std::map` gastaba cerca del 95% del hilo. Con una tabla de páginas plana pasaron de unos 11 s a 1 s de tiempo real por segundo emulado. El PR seguía abierto ([Vita3K #4246](https://github.com/Vita3K/Vita3K/pull/4246)).
   - En touchHLE, fastmem tuvo un "efecto dramático" ([touchHLE #39](https://github.com/touchHLE/touchHLE/issues/39)).
   - La mejora del 15-60% que se atribuye a yuzu está SIN CONFIRMAR ([yuzu](https://yuzu-emu.org/entry/yuzu-progress-report-jun-2021/)).
2. **Funciones básicas (memcpy, memset, malloc) ejecutadas en el PC, no dentro de la CPU emulada.**
   - Todos los proyectos que pude revisar lo hacen así. r-fluncapped dice que sus funciones de apoyo corren fuera del JIT ([PR](https://github.com/Max1potzac/r-fluncapped/pull/1)).
   - PvZ2Native y PvZ-2-RE usan un módulo nativo por cada .so de Android (enlaces de arriba).
   - Box64 dice que usar la libc del PC le da un rendimiento sorprendente ([Box64](https://github.com/ptitSeb/box64)).
   - No encontré ningún proyecto que haga memcpy dentro de la CPU emulada (SIN CONFIRMAR en ningún sentido).
3. **No parar la CPU emulada en cada llamada al sistema.**
   - Vita3K para la ejecución en cada import ([Vita3K](https://github.com/Vita3K/Vita3K/blob/master/vita3k/cpu/src/dynarmic_cpu.cpp)), y touchHLE también para, guarda los registros y sigue ([touchHLE](https://hikari.noyu.me/blog/2023-04-13-touchhle-in-depth-1-function-calls.html)).
   - Azahar (Citra), en cambio, atiende la llamada directamente dentro del callback, sin parar ([Azahar](https://github.com/azahar-emu/azahar/blob/master/src/core/arm/dynarmic/arm_dynarmic.cpp)).
4. **Ajustes de Dynarmic** ([config.h](https://raw.githubusercontent.com/lioncash/dynarmic/master/src/dynarmic/interface/A32/config.h)):
   - Una entrada `nullptr` en la tabla de páginas manda ese acceso por el camino lento.
   - `enable_cycle_counting=false` evita las llamadas AddTicks/GetTicksRemaining.
   - `code_cache_size` puede llegar a unos 2 GiB en x64.
   - `fastmem_pointer` apunta a una zona de 4 GB.
   - Las opciones seguras `BlockLinking`, `ReturnStackBuffer` y `FastDispatch` se ahorran búsquedas en el despachador ([optimization_flags.h](https://raw.githubusercontent.com/lioncash/dynarmic/master/src/dynarmic/interface/optimization_flags.h)).
5. **Ignorar el monitor global.** En Eden, "Ignore global monitor" acelera el código con muchos bloqueos, pero puede dejar el juego bloqueado para siempre. Solo valdría como opción experimental ([Eden](https://github.com/eden-emulator/mirror/blob/master/docs/user/Settings.md)).
6. **Guardar la traducción del código.** Reflourished-Darwin traduce una vez en el primer arranque y lo guarda en `<data>/translated` ([runtime/win README](https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/runtime/win/README.md)). Ellos traducen por adelantado, no con JIT, así que para nosotros es solo una idea a estudiar.

### Gráficos, carga y ratón

- **Menos comprobaciones de OpenGL.** ea192000 se salta las llamadas `glGet*` y `glGetError` en cada dibujo, salvo con `[gl] strict=1`. También sube las texturas ETC1 como ETC2 y reparte el decodificador entre varios hilos ([commit 89947d05](https://github.com/ea192000/PvZ2Native/commit/89947d056204319e9bad089e3296efcae836be74)).
- **Vsync apagado durante la carga.** ea192000 lo apaga mientras se ve la pantalla de carga, para acelerar el arranque ([commit 77846460](https://github.com/ea192000/PvZ2Native/commit/77846460caf1a3e546e9928cad1fae60b9526c85)).
- **Puntos calientes que midió Reflourished-Darwin** ([runtime/win README](https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/runtime/win/README.md)):
  - Comprobar el registro de coma flotante (MXCSR) al entrar en cada función se llevaba hasta media imagen lenta.
  - La pantalla de Noticias recorta unos 50.000 polígonos por imagen. Iba a unos 41 fps y pasó a 172-175 fps al hacerlo en el lado del PC.
- **Ratones de 8000 Hz.** Un ratón así bajaba el juego a 31-38 fps. Lo arreglaron mandando como mucho un movimiento por dedo en cada vuelta ([GAME-NOTES](https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/docs/GAME-NOTES.md)).

### Reloj, internet y tienda (lo que suele estar detrás del problema del "wifi")

- **Reloj del juego.** Sin servidor, el reloj del motor daba fechas de alrededor de 2030. La solución de ea192000 devuelve la hora del PC con su zona horaria, y trata `time_t` como número sin signo para pasar de 2038 ([commit 77846460](https://github.com/ea192000/PvZ2Native/commit/77846460caf1a3e546e9928cad1fae60b9526c85)).
- **Opción `force_date`** (ea192000). Desplaza la fecha en `time`, `gettimeofday`, `clock_gettime`, en las marcas de tiempo de la entrada y en las esperas ([commit 89947d05](https://github.com/ea192000/PvZ2Native/commit/89947d056204319e9bad089e3296efcae836be74)).
- **Cabecera `Date` del CDN.** Es obligatoria. Sin ella, el contenido con fecha no aparece. Sin conexión, Reflourished-Darwin usa el reloj del PC en UTC ([GAME-NOTES](https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/docs/GAME-NOTES.md)).
- **Eventos.** ea192000 imita el CDN desde `userdata/CDN.<versión>`, rellenado con los paquetes del OBB ([commit 89947d05](https://github.com/ea192000/PvZ2Native/commit/89947d056204319e9bad089e3296efcae836be74)). Ver la decisión 1 de la sección 6.
- **Precios de la tienda.** Salían "BUY" o en blanco porque se agotaban los identificadores JNI. Lo arreglaron guardando el catálogo por cada producto ([v2026.10.16](https://github.com/ea192000/PvZ2Native/releases/tag/v2026.10.16)).
- **NO copiar:**
  - `emulate_iap` de ea192000, que hace gratis las compras ([README](https://raw.githubusercontent.com/ea192000/PvZ2Native/main/README.md)).
  - Los "mocks de facturación y verificación de tienda" de PvZ-2-RE ([README](https://raw.githubusercontent.com/SrDicov/PvZ-2-RE/main/README.md)).
  - Las dos cosas chocan con nuestra regla de no falsear compras.

### Cuelgues conocidos que conviene buscar en el nuestro

Salvo que se indique otra cosa, vienen de [GAME-NOTES de Reflourished-Darwin](https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/docs/GAME-NOTES.md).

- **Cierre al empezar un nivel.** En los niveles Holiday Mashup el juego escribe 1 byte más allá de un `PopAnimRig` de 664 bytes. Eso corrompe la memoria de Windows y cierra el juego (0xc0000374).
  - Lo arreglaron redondeando malloc a tamaños parecidos a los de Android: pasos de 16 bytes hasta 128, cuatro tamaños por cada duplicación hasta 64 KiB y páginas enteras a partir de ahí.
- **Cuelgue al arrancar.** `Resources_GetAssetFileSize` tiene que devolver -1 si falta un archivo. Devolver 0 deja colgado el arranque.
- **Cambiar el tamaño de la ventana durante el arranque** cierra el juego.
- **Pulsar una tecla y hacer clic en la misma imagen** puede cerrar el juego.
- **Clics que no responden al final de una misión épica.** Se superponen dos pantallas de premio y la que queda huérfana se come todos los clics ([ea192000 c86dd8a0](https://github.com/ea192000/PvZ2Native/commit/c86dd8a0c3157b21ccaa58ed0a4b6296ea5ea1a3)).
- **Tienda congelada.** Comprar con las compras desactivadas congelaba el juego. ea192000 lo corrigió ([v2026.10.16](https://github.com/ea192000/PvZ2Native/releases/tag/v2026.10.16)).
- **"El nivel se congela al empezar".** No encontré ningún informe público de este fallo genérico en los ports con Dynarmic (SIN CONFIRMAR).

---

## 6. Decisiones que necesitas tomar

1. **Eventos online (Piñata Party, Penny's Pursuit, eventos con fecha).** Según la wiki necesitan internet.
   - **A:** dejarlos como en el original, que sin conexión no funcionan.
   - **B:** imitar el CDN en local, como hace ea192000.
   - La opción B podría chocar con la regla de no saltarse los servicios de EA, así que necesita tu decisión explícita.
   - Arena no se puede hacer sin conexión, porque necesita a otros jugadores.
2. **Reloj del juego.** Propuesta: usar la hora del PC en UTC, como hacen los demás proyectos. ¿Añadimos también una opción tipo `force_date` para cambiar la fecha, apagada por defecto?
3. **Niveles de plantas.** ¿Permitimos un "modo clásico" opcional que los quite o suavice? No finge compras, pero cambia un avance que el juego vende.
4. **Plantas premium.** Propuesta: no desbloquearlas gratis y solo asegurarnos de que el camino original (semillas, gemas ganadas jugando) funcione sin conexión. ¿Te parece bien?
5. **Perfiles.**
   - El juego quitó el botón de crear perfil en la 7.0.1 (solo fragmento de búsqueda), y en 13.5.2 está SIN CONFIRMAR.
   - Las reglas dicen que primero se usa lo del juego original. Si la 13.5.2 no lo tiene, ¿quieres que el launcher gestione varias partidas guardadas por separado, copiando el comportamiento original?
6. **Primer gran proyecto.** ¿Por dónde empezamos?
   - un mundo nuevo en el portal eléctrico;
   - el "modo 2013" con puertas y llaves;
   - la música quitada, si las pistas siguen en tu copia;
   - o las mejoras permanentes de la tienda.
7. **Arte del mundo nuevo.** ¿Quién lo dibuja y de qué tema es? Tiene que ser 100% nuestro, sin copiar los mundos de Reflourished ni el arte de EA.
8. **Licencias de las herramientas.** Las mejores herramientas son GPL o AGPL. Opciones:
   - **A:** usarlas como programas separados.
   - **B:** escribir nuestro propio lector de formatos.
   - **C:** cambiar la licencia del proyecto a una compatible.
9. **Riesgo legal de repartir mods.** Aunque solo repartamos nuestros cambios, los términos de EA prohíben obras derivadas sin permiso. ¿Repartimos mods públicamente o los dejamos solo para uso local?
10. **Velocidad frente a seguridad.** ¿Aceptamos opciones experimentales con riesgo de bloqueo (como "ignorar el monitor global") si van apagadas por defecto?