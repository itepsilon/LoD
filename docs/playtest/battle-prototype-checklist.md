# Ascendant — Battle Prototype Playtest Checklist

Run through this checklist in the Unreal Editor (`L_BattleArena`, PIE or Standalone `-game` at **2560×1440**) after `scripts/build.sh`, `scripts/seed-content.sh`, `scripts/test.sh`, and `scripts/test.sh ArenaE2E` all pass.

## 1. Startup & Arena Framing
- [ ] Opening `Ascendant.uproject` loads `/Game/Maps/L_BattleArena` with zero Map Check or Output Log errors.
- [ ] Pressing **Play** spawns the stone disc floor, 12-pillar ring, lighting/sky/fog, 3 tinted party heroes on the left (`-X`), and 3 distinct enemy silhouettes (`Humanoid`, `Brute`, `Wisp`) on the right (`+X`).
- [ ] Exposure stays stable (`PostProcess` histogram clamp) without brightness pumping between shots.

## 2. Chain Strike Timing Feel (Perfect / Good / Miss)
- [ ] **Dart (`Ember Rush`, 3 beats):** Pressing `SpaceBar` / `A` right as the shrinking ring meets the target circle yields `Perfect!` (star icon, 0.08 s hit-stop, light camera shake, ×1.5 SP gain); slightly early/late yields `Good` (circle icon, 0.05 s hit-stop); pressing far early or letting the window expire yields `Miss` (`X` icon) and ends the chain early while keeping prior hits.
- [ ] **Iselle (`Needle Dance`, 4 quick beats):** Consecutive rings remain visually distinct and never overlap.
- [ ] **Brannoc (`Anvil Drop`, 2 heavy beats):** Slower cadence and heavier per-beat damage feel distinct from Dart and Iselle.

## 3. Counter Beat Readability
- [ ] Attacking **Mirror Wisp** triggers a **Counter Beat** on ~25% of Chain Strikes (never on beat 1).
- [ ] Counter Beat is unmistakable without relying on color alone: rotated diamond marker + `!` glyph in counter color.
- [ ] Landing the Counter Beat continues the Chain Strike normally; missing it ends the chain and Mirror Wisp immediately retaliates against the striker.

## 4. Spirit, Ascension & Ascended Strike Dial
- [ ] Landing ~4 full Chain Strikes fills a hero's **Spirit** bar to `100`, enabling the **Ascend** command.
- [ ] Choosing **Ascend** consumes 100 SP, plays the 1.2 s Ascension presentation (emissive glow, 1.15× scale-up, expanding one-shot emissive burst sphere), and advances to the next turn without consuming one of the 3 Ascended turns.
- [ ] On an Ascended hero's turn, **Attack** reads **Ascended Strike** and opens the sweeping-needle **Dial** prompt showing highlighted arc zones and hit pips (`0 / 5` … `5 / 5` for Dart, `6` for Iselle, `4` for Brannoc).
- [ ] Pressing inside each zone scores a hit and jab; pressing outside a zone, double-pressing the same zone pass, or waiting a full sweep ends the sequence; defeating the target ends the sequence immediately.
- [ ] After the 3rd Ascended turn resolves, the hero reverts to normal scale/material (`AscensionEnded`).

## 5. Defend, Enemy AI & Popups
- [ ] Choosing **Defend** places the hero in crouch + shield pose, heals 10% Max HP (`+N` popup with `+` icon), halves incoming damage until that hero's next turn, and clears the shield pose at the start of their next turn.
- [ ] **Ironhide Brute** mixes Basic Attack, Strong Attack (heavy hit reaction + heavy camera shake when damage ≥ 20% Max HP), and self-Buff (`Power Up` popup).
- [ ] Defeated enemies collapse onto the arena floor via `DefeatCollapse` (while primitive-fallback actors tip over and hide); defeated enemies are excluded from target selection and turn-order preview.

## 6. Camera Clarity
- [ ] Verify all 5 shots (`Overview`, `ActorFocus`, `StrikeCloseUp`, `TargetFocus`, `Victory`): smooth exponential blends, party consistently on screen left and enemies on screen right, and zero clipping through the floor or pillar ring.

## 7. Input Parity (Gamepad, Keyboard, Mouse)
- [ ] Complete at least 2 full turns using **gamepad only** (D-Pad / Left Stick + Face Bottom / Right + Options) without touching mouse or keyboard.
- [ ] Complete at least 2 full turns using **keyboard only** (`WASD` / Arrows + `Enter` / `SpaceBar` + `Escape` + `Tab`).
- [ ] Verify **mouse clicks** select and confirm command rows, target rows, options rows, and results buttons without breaking subsequent keyboard/gamepad input.

## 8. Options, Accessibility & Latency Calibration
- [ ] Open **Options** (`Tab` / `O` / Gamepad Options) during `AwaitingCommand`:
  - [ ] Toggle **Timing Assist** ON and verify Chain Strike Good bands and Ascended Strike dial zones visibly widen by ×1.5 and judge wider presses.
  - [ ] Run **Calibrate Latency**: press Strike on all 8 converging pulses, verify a suggested offset (`ms`) appears, verify D-Pad Left/Right (or mouse click) toggles selection between **Apply** and **Try Again** (with **Try Again** restarting calibration and **Apply** storing the offset), close Options, and confirm the offset persists across battle restart.
  - [ ] Toggle **Auto-Strike** ON and verify Chain Strikes and Ascended Strikes resolve automatically with zero button presses.

## 9. End-of-Battle Loop
- [ ] Defeating all enemies shows the **Victory** modal with total XP earned (`200 XP earned` for Prologue) and **Play Again**; confirming restarts a fresh battle cleanly.
- [ ] Allowing the party to be wiped out shows the **Defeat** modal with **Retry**; confirming restarts a fresh battle cleanly.

## 10. Performance Budget (M1 Max, 2560×1440)
- [ ] Open the console (`~`) and run `stat fps` and `stat unit` during active play (including Ascension burst and multi-popup strikes).
- [ ] Frame rate holds **60 fps** (`Frame` ≤ **16.6 ms**) with no hitches during command submission or strike transitions.

## 11. Audio & Niagara VFX Feel
- [ ] **Pre-Beat Anticipation & Counter Warning Clarity:** During Chain Strikes (with **Audio Beat Guide** ON), hear a clean rising anticipation whoosh before each normal beat and an unmistakable high dual-tone warning before **Mirror Wisp** Counter Beats, plus crisp dial zone-entry ticks during Ascended Strikes. Toggle **Audio Beat Guide** OFF in Options and confirm pre-beat/zone guide cues silence while hit impacts continue.
- [ ] **+2 Semitone Combo Pitch Progression:** Land consecutive beats in a 3–5 beat Chain Strike (e.g., Dart's `Ember Rush` / `Skyfall Edge` or Iselle's `Needle Dance`) and confirm each successive Perfect/Good impact steps up cleanly by **+2 semitones** with zero timing drift during hit-stop.
- [ ] **Seamless 3-Stem Adaptive Music:** Confirm `SW_Music_Base` loops cleanly across its 16 s boundary with zero clicks/pops; entering a Chain Strike or Ascended Strike smoothly swells `SW_Music_Strike` in phase; triggering **Ascend** layers `SW_Music_Ascended` cleanly for all 3 Ascended turns; Victory/Defeat ducks the soundtrack behind the stinger.
- [ ] **World-Space Niagara Bursts Unaffected by Hit-Stop:** Land Perfect, Good, Counter, Heavy, Heal, Ascension, and Defeat events and confirm world-space Niagara bursts emit smoothly at full speed even during combatant `CustomTimeDilation` hit-stop freezes.
- [ ] **Persistent Combatant Auras:** Verify `DefendAura` attaches when choosing **Defend** and clears at the hero's next turn, `EnemyBuffAura` persists while an enemy buff is active, and `AscensionAura` stays attached across all 3 Ascended turns and clears cleanly upon `AscensionEnded` or defeat.
- [ ] **Calibration Audio Ticks:** Open **Options → Calibrate Latency** and verify each of the 8 pulses fires a sharp, immediate `SW_CalibrationPulse` audio click locked to the ring convergence.
- [ ] **Live Music & SFX Volume Sliders:** Adjust **Music Volume** and **SFX Volume** (`0%`–`100%`) in **Options** and verify audible levels update immediately (including `0%` full mute) and persist across battle restart.

## 12. Skeletal Characters, Weapons & Beat-Synced Animations
- [ ] **Articulated Rigs, 6-Slot Lumen PBR `SKM_Dart` & Weapons:** Confirm **Dart** renders with the sculpted 21-bone `SKM_Dart` rig preserving all 6 distinct authored Lumen PBR material slots (`M_Dart_CrimsonArmor`, `M_Dart_HairBlonde`, `M_Dart_HeadbandRed`, `M_Dart_Skin`, `M_Dart_DarkCloth`, `M_Dart_BrownLeather`) across both `L_BattleArena` and `L_SanctumApproach` while supporting white hit-flashes, Ascension emissive aura, and live `weapon_r` Broadblade tinting; confirm **Iselle** (Rapier-Lance), **Brannoc** (Warhammer), and all 3 enemies render distinct articulated silhouettes (`SKM_Humanoid`, `SKM_Brute`, `SKM_Wisp`) with dynamic tint, hit-flash, and Ascension emissive glow.
- [ ] **Beat-Warped Strike Alignment & Hit-Stop:** Run Chain Strikes on Dart (`Ember Rush`), Iselle (`Needle Dance`), and Brannoc (`Anvil Drop`) and confirm each swing's windup accelerates/warps smoothly to hit its contact pose right as the beat ring closes, holds crisply during Perfect (`0.08 s`) / Good (`0.05 s`) hit-stop, alternates `SlashA` / `SlashB` into a leaping `StrikeFinisher`, and triggers `WhiffRecoil` on `Miss`.
- [ ] **Counter Retaliation & Ascended Dial Swings:** Miss a Mirror Wisp Counter Beat and confirm Mirror Wisp plays `CounterAttack` while the hero flinches; enter Ascension and confirm `AscendTransform -> AscendedIdle` and crisp `DialSlash` / `StrikeFinisher` hits during the Ascended Strike dial.
- [ ] **Defend Stance, Victory & Defeat Collapse:** Confirm Defend holds the skeletal `DefendLoop` guard stance + `DefendAura` Niagara effect without the grey-box shield cube, Victory loops `VictoryLoop` without vertical primitive bounce, defeated enemies collapse onto the floor via `DefeatCollapse` and stay visible until battle end/restart, and frame time holds **60 fps** (`Frame` ≤ **16.6 ms**).

## 13. Sequencer Ascension Cinematics & Lumen/Nanite Arena Art
- [ ] **Shattered Astral Sanctum Stage & Sightlines:** Open `/Game/Maps/L_BattleArena`, press **Play**, and confirm the octagonal stepped stone dais (`Z = 0` deck), glowing inlaid astrolabe rune ring, 10 fluted columns, 4 broken arch lintels, 10 low balustrades, 6 flickering warm braziers, and 8 levitating outer monolith shards frame the encounter with zero camera occlusion across `Overview`, `ActorFocus`, `StrikeCloseUp`, and `Victory` shots.
- [ ] **Lumen GI, Reflections & Shadows:** Confirm warm twilight directional sun + cool skylight cast crisp shadows from columns and combatants across the stone dais, and warm brazier firelight + blue floor astrolabe runes cast visible Lumen GI bounce onto surrounding stonework.
- [ ] **Per-Hero 3-Shot Sequencer Ascension Cinematics:** Fill Spirit to `100 SP` on **Dart**, **Iselle**, and **Brannoc** and trigger **Ascend** on each; confirm `2.35:1` letterbox bars + `"Confirm / Back: Skip"` appear while tactical HUD panels tuck away, each hero plays a distinct 3-shot camera sequence (`LS_Ascend_Dart`, `LS_Ascend_Iselle`, `LS_Ascend_Brannoc`) centered on their party slot (`0`, `1`, or `2`), and tactical HUD + `ABattleCameraRig` restore seamlessly when the sequence finishes.
- [ ] **Instant Skip & Options Modes (`Full` / `Short` / `Off`):** Trigger **Ascend** and press `Enter`/`SpaceBar`/`Escape` (or Gamepad `Cross`/`Circle`) mid-sequence to confirm instant skip with zero stuck holds or letterbox bars; then open **Options → Ascension Cinematics** and verify `Short` (`~1.2 s` accelerated playback) and `Off` (skips Sequencer cut, keeping the compact `0.55 s` burst).
- [ ] **Reactive Ascension Arena Mood & 60 fps Budget:** Confirm the sanctum sky deepens and floor/monolith runes surge with the Ascended hero's signature tint throughout active Ascended turns before easing back to twilight slate when Ascension ends, holding **60 fps** (`Frame` ≤ **16.6 ms**) at `2560×1440` (`stat unit`).

## 14. Party Progression, Consumable Pouch, Camp Menu & Save/Load
- [ ] **In-Battle Item Sub-Menu & Revive:** During `AwaitingCommand`, select **Item** in the 4-command battle menu (`Attack`, `Defend`, `Item`, `Ascend` / `Magic`) and test all 6 consumables:
  - [ ] `Sunleaf Tonic` heals a damaged living ally (`+180 HP`) and `Starwell Elixir` heals a damaged living ally (`+420 HP`); both play `Heal` SFX + `HealShimmer` VFX and decrement the Pouch count.
  - [ ] `Cinder Draught` grants `+50 Spirit` to an ally toward Ascension.
  - [ ] `Dawnspark Balm` targets a KO'd hero, revives them at `50% Max HP`, and cleanly transitions them out of `DefeatCollapse` back into `Idle` and turn-order rotation.
  - [ ] `Sanctum Mist` heals all living allies (`+160 HP` each) without reviving KO'd heroes.
  - [ ] `Moondew Phial` restores `+40 MP` to one ally whose MP is below `MaxMP` (with `+40 MP` popup and azure MP progress bar update).
- [ ] **Rich Victory Reward Summary:** Clear **Outer Steps** (`200 XP`) and confirm the Victory screen reports `Lv 1 -> Lv 2`, stat deltas (`HP / ATK / DEF / SPD`), newly unlocked Lv 2 Chain Strikes (`Twin Fang`, `Gale Thread`, `Quarry Breaker`), guaranteed item drops (`2× Sunleaf Tonic`, `1× Cinder Draught`), Mastery rank-up lines once a Chain Strike crosses a rank threshold (`10 / 25 / 50` completions), and Pouch overflow notices when at the `32/32` cap.
- [ ] **4-Tab Camp & Party Modal & Retreat to Camp:**
  - [ ] Open **Camp & Party** from Victory (or open **Options** mid-battle and confirm **Retreat to Camp** — verifying pre-battle HP, MP, Spirit, and Pouch quantities are untouched).
  - [ ] **Party & Chains:** Equip newly unlocked Lv 2 / Lv 4 Chain Strikes (`Twin Fang` / `Skyfall Edge`, `Gale Thread` / `Aether Spiral`, `Quarry Breaker` / `Titan Sunder`) and verify Mastery rank progress displays accurately.
  - [ ] **Pouch & Rest:** Use a healing or MP recovery item (such as `Sunleaf Tonic` or `Moondew Phial`) from the Pouch on a hero, then trigger **Rest at Camp** to restore all party heroes to `100% MaxHP` and `100% MaxMP` (preserving current Spirit).
  - [ ] **Encounters:** Verify **Colonnade Wardens** unlocks after clearing **Outer Steps** and **Shattered Dais Vanguard** unlocks after clearing **Colonnade Wardens**, and launch all 3 tiers cleanly.
  - [ ] **Save / Load:** Save to Slots 1–3, start a **New Campaign** (or alter state), load back from a slot, and verify party levels, XP, HP, MP, equipped chains, Mastery counts, Pouch inventory, and cleared/active encounters restore accurately.

## 15. 3D Field Exploration (`L_SanctumApproach`) & Seamless Field ↔ Battle Transitions
- [ ] **Startup Map, Nanite Field Props & Traversal:** Opening `Ascendant.uproject` loads `/Game/Maps/L_SanctumApproach` (`AAscendantFieldGameMode`) with zero Map Check or Output Log errors. Pressing **Play** spawns **Dart** (`AFieldHeroCharacter` with 6-slot PBR `SKM_Dart`) in the **Sanctuary Forecourt**; verify smooth walking, sprinting (`LeftShift` / `L1`), camera look, and climbing both 12-step `SM_Field_Staircase` flights (`CTF_USE_COMPLEX_AS_SIMPLE` collision) onto **Outer Steps**, **Shattered Colonnade**, and **Inner Sanctum Dais** at **60 fps** (`Frame` ≤ **16.6 ms**).
- [ ] **Threat Sigil & Roaming Battle Transition:** Sprint through **Outer Steps** or **Shattered Colonnade** and confirm the floating `SM_Field_ThreatSigil` crystal progresses cleanly through `Safe` (hidden) → `Low` (sapphire) → `Rising` (amber) → `Imminent` (pulsing crimson) and triggers a smooth camera dive into `L_BattleArena`.
- [ ] **Milestone Guardians:** Approach or press **Interact** (`E` / `Enter` / `Cross`) on the **Outer Steps**, **Colonnade Wardens**, and **Shattered Dais Vanguard** guardians (`AFieldGuardianActor`) to launch their respective encounter tiers; verify defeated guardians vanish permanently while retreating from battle leaves them on patrol.
- [ ] **Supply Reliquaries:** Open all three reliquaries (`Reliquary_Forecourt`: `2× Sunleaf Tonic`, `Reliquary_Colonnade`: `2× Cinder Draught`, `1× Moondew Phial`, `Reliquary_Overlook`: `1× Starwell Elixir`, `1× Dawnspark Balm`), confirming Pouch quantities update, the rune gem & point light dim, and opened state persists across battles.
- [ ] **Sanctum Rest Shrine:** Interact with the Forecourt **Sanctum Rest Shrine** (`AFieldShrineActor`) while injured, spent on MP, or carrying Threat; confirm all heroes heal to `100% MaxHP` & `100% MaxMP` (preserving current Spirit), the Threat meter resets to `0`, and `NS_HealShimmer` plays cleanly.
- [ ] **Battle → Field Return & SaveGame v3 Persistence:** Clear or retreat from a battle triggered from `L_SanctumApproach`, verify seamless return to the saved field location/yaw with arrival grace, open **Camp & Party** (`Tab` / `M` / `Triangle`), save to Slots 1–3, alter position or reload, and confirm field coordinates, hero `CurrentMP`, Threat meter, opened reliquaries, and cleared guardians restore accurately.

## 16. Ascended Elemental Magic, Affinities, Status Effects & Strike UX
- [ ] **MP Bars, Elemental Badges & Dynamic `Magic` Command:** Verify Battle HUD party cards display an azure MP progress bar + numeric readout (`Dart 60`, `Iselle 80`, `Brannoc 55` base at Lv 1) and elemental badges (`EMB`, `GAL`, `STN`), enemy cards display elemental badges (`Husk Sentry: GAL`, `Ironhide Brute: STN`, `Mirror Wisp: AST`, `Ashen Halberdier: EMB`, `Obsidian Juggernaut: STN`, `Astral Archon: AST`, `Eclipse Wisp: ECL`), and ascending any hero dynamically swaps the 4th battle command from **Ascend** to **Magic** (disabled if MP is insufficient for all unlocked spells).
- [ ] **Lv 1 & Lv 3 Ascended Spells & Elemental Affinities (`WEAK!` / `RESIST`):**
  - [ ] Cast **Dart's** `Cinder Flare` (`20 MP`, Single Enemy) on `Husk Sentry` (`Gale`) and verify `1.5×` `WEAK!` popup + `BRN` status chip (`8% MaxHP` Ember Burn tick at turn start); cast on `Ashen Halberdier` (`Ember`) to confirm `0.5×` `RESIST`.
  - [ ] Cast **Iselle's** `Zephyr Mend` (`20 MP`, All Allies) and verify `+170 HP` party heal + `HST` (`Haste`, `+30%` Speed) chips; at **Lv 3**, cast `Tempest Lance` (`35 MP`, Single Enemy) on `Ironhide Brute` / `Obsidian Juggernaut` (`Stone`) for `1.5×` `WEAK!` + `SND` (`Sunder`, `-30%` Defense).
  - [ ] Cast **Brannoc's** `Earthen Aegis` (`20 MP`, All Allies) and verify `+90 HP` party heal + `BAR` (`Barrier`, `-35%` incoming damage) chips; at **Lv 3**, cast `Tectonic Shatter` (`35 MP`, All Enemies) and **Dart's** `Solar Tempest` (`35 MP`, All Enemies) to confirm AoE spell bursts and Victory `learned ...!` unlock notifications upon reaching Lv 3.
  - [ ] Verify **Ascended Strike** dial hits carry the hero's elemental affinity (`WEAK!` / `RESIST` popups), while Tier 2/3 enemy Strong Attacks (`Ashen Halberdier`, `Obsidian Juggernaut`, `Astral Archon`, `Eclipse Wisp`) deal elemental damage and inflict `Burn` or `Sunder` chips.
- [ ] **Moondew Phial (`+40 MP`), Field HUD MP & SaveGame v3:**
  - [ ] Confirm a fresh campaign starts with `11 / 32` Pouch items including `2× Moondew Phial`, clearing **Colonnade Wardens** drops `1× Moondew Phial`, and opening `Reliquary_Colonnade` grants `2× Cinder Draught` + `1× Moondew Phial`.
  - [ ] Spend `Moondew Phial` in battle (**Item**) and in **Camp → Pouch & Rest** to restore `+40 MP` (verifying `+40 MP` popup in battle, azure MP progress bar + numeric readout updates on Battle HUD, and numeric `cur/max MP` readout updates on Field HUD and Camp **Party & Chains**).
  - [ ] Verify **Camp → Party & Chains** displays each hero's unlocked and Lv 3 locked Ascended Spells, **Rest at Camp** and the Forecourt **Sanctum Rest Shrine** restore both `100% MaxHP` and `100% MaxMP` (preserving Spirit), and saving/loading Slots 1–3 preserves `CurrentMP` (with legacy v1/v2 saves migrating to full scaled `MaxMP`).
- [ ] **Strike Mouse-Click & `Enter` Key UX:**
  - [ ] Confirm Chain Strike rings and the Ascended Strike dial display `Strike! [Space / Click]`.
  - [ ] Confirm `SpaceBar`, `Enter`, Gamepad `Cross` / `A`, and **Left-Click** all register timed Strike hits cleanly during `Striking`, while Left-Clicking Battle commands, Spell/Item menus, Options, or Camp modals never fires unintended Strikes outside `Striking`.

## 17. Equipment, Relics & Armory (Slice 5A)
- [ ] **Starter Loadout & Lv 1 Baseline Parity:** Start a fresh campaign and open **Camp & Party → Armory** (`Tab` / `M` / `Triangle` on `L_SanctumApproach`, or from Victory):
  - [ ] Confirm **Dart** starts with `Iron Broadblade` + `Wayfarer Brigandine` (`420 HP`, `60 MP`), **Iselle** starts with `Zephyr Foil` + `Wayfarer Brigandine` (`330 HP`, `80 MP`), **Brannoc** starts with `Quarry Maul` + `Wayfarer Brigandine` (`520 HP`, `55 MP`), and `1× Vanguard Crest` (`+2 SPD`, `+25% Spirit Gain`) is available in the Armory.
- [ ] **5-Tab Camp Armory UI & Shared-Pool Rules:**
  - [ ] Navigate all 5 Camp tabs (`Party & Chains`, `Armory`, `Pouch & Rest`, `Encounters`, `Save / Load`) using keyboard, gamepad, and mouse clicks.
  - [ ] On **Armory**, cycle candidates for any hero's Weapon, Armor, and Relic slots and confirm live stat delta previews (`HP / MP / ATK / DEF / SPD`) and passive summaries update before confirming.
  - [ ] Equip `Vanguard Crest` on one hero and verify it is no longer available to double-equip on another hero until unequipped (`None` on the Relic slot) or swapped; verify hero-restricted weapons (`Iron Broadblade` / `Sunforged Broadblade` for Dart, `Zephyr Foil` / `Aethergrace Lance` for Iselle, `Quarry Maul` / `Monolith Warhammer` for Brannoc) only appear for their owner.
- [ ] **First-Clear Gear Drops & Field Reliquary Gear Pickups:**
  - [ ] Clear **Outer Steps** for the first time and verify the Victory summary reports first-clear drops `Cinderward Talisman` and `Ironwill Anklet`; clear **Outer Steps** a second time and verify those first-clear gear drops are not duplicated.
  - [ ] Clear **Colonnade Wardens** for `Sunforged Broadblade` + `Aethergrace Lance` and **Shattered Dais Vanguard** for `Monolith Warhammer` + `Astral Aegis Plate`.
  - [ ] Open `Reliquary_Colonnade` (`Stoneward Hauberk`) and `Reliquary_Overlook` (`Starweaver Charm`) on `L_SanctumApproach` and verify field toast notifications announce the new Armory gear alongside consumables.
- [ ] **Live 3D Weapon Tinting (Field & Battle):**
  - [ ] Equip `Sunforged Broadblade` on **Dart** in Field Camp and confirm Dart's 3D Broadblade mesh shifts immediately to its solar-gold tint upon closing Camp (while preserving all 6 authored `M_Dart_*` body materials); enter `L_BattleArena` with `Sunforged Broadblade`, `Aethergrace Lance` (crystalline-teal), and `Monolith Warhammer` (ancient-bronze) equipped and confirm all three heroes display their upgraded weapon tints in combat.
- [ ] **All 4 Combat Passives in Action:**
  - [ ] **Elemental Ward (`0.65×`):** Equip `Cinderward Talisman` (`Ember` ward), `Stoneward Hauberk` (`Stone` ward), or `Astral Aegis Plate` (`Astral` ward) and confirm matching elemental enemy Strong Attacks deal reduced (`0.65×`) damage.
  - [ ] **Status Immunity (`BURN IMMUNE!` / `SUNDER IMMUNE!`):** Equip `Cinderward Talisman` (`Burn` immunity) against `Ashen Halberdier` / `Eclipse Wisp` or `Ironwill Anklet` (`Sunder` immunity) against `Obsidian Juggernaut` / `Astral Archon`, and confirm incoming status infliction is blocked with a `BURN IMMUNE!` / `SUNDER IMMUNE!` (`{0} IMMUNE!`) popup, SFX, and VFX feedback.
  - [ ] **Spirit Gain Bonus:** Equip `Vanguard Crest` (`+25%`) or `Sunforged Broadblade` (`+10%`) and confirm Chain Strike beats award boosted Spirit toward Ascension.
  - [ ] **Spell Power Bonus:** Equip `Starweaver Charm` (`+25% Spell Power`, `+25 MP`) and confirm Ascended Spell damage and heals scale up by `1.25×`.
- [ ] **SaveGame v4 Persistence & Legacy Migration:**
  - [ ] Equip upgraded weapons, armor, and relics, save to Slots 1–3, start a **New Campaign** (or swap loadouts), reload the slot, and confirm Armory counts, equipped hero loadouts, effective stats, and live 3D weapon tint restore accurately across Field ↔ Battle transitions (and legacy saves storing `"Rhen"` migrate transparently to `"Dart"` with level, XP, gear, and mastery intact).

## 18. Multi-Phase Sanctum Sovereign Boss Finale & Campaign Clear (Slice 5B)
- [ ] **Inner Sanctum Dais Apex Staging (`Guardian_SanctumSovereign`):**
  - [ ] Traverse `L_SanctumApproach` to the Inner Sanctum Dais (`(13150, 0, 480)`) and confirm `Guardian_SanctumSovereign` stands stationary facing `-X` (`180°`) in its gilded `Humanoid` rig with `SM_Weapon_Broadblade`, never triggers proximity aggro even when Dart stands beside it, displays the locked prompt before `Shattered Dais Vanguard` is cleared, and unlocks for deliberate **Interact** (`E` / `Enter` / `Cross`) once `Shattered Dais Vanguard` is defeated.
- [ ] **Event-Driven Top-Center Boss Banner (`UBattleBossBannerWidget`) & Phase Shifts:**
  - [ ] Start Encounter 4 (`Sanctum Sovereign`) and confirm the top-center Boss Banner displays `Sanctum Sovereign`, `PHASE I • ASTRAL`, a continuous element-tinted HP progress bar with numeric `2400 / 2400 HP` readout, and zero premature state jumps before damage events arrive.
  - [ ] Reduce the Sovereign to `≤ 65% HP` (`1560 / 2400`) and verify the `PHASE II — Ember!` floating popup, boss banner update (`PHASE II • EMBER`), debuff purge (clearing any active `Burn`/`Sunder`), audio/VFX burst, and live 3D body & weapon tint shift from gilded Astral gold to molten Ember.
  - [ ] Reduce the Sovereign to `≤ 30% HP` (`720 / 2400`) and verify the `PHASE III — Eclipse!` floating popup, boss banner update (`PHASE III • ECLIPSE`), debuff purge, audio/VFX burst, and live 3D body & weapon tint shift to twilight Eclipse violet.
- [ ] **Telegraphed `Sovereign Judgment` AoE Loop:**
  - [ ] In Phase II or Phase III, observe the Sovereign's 1-turn windup (`GATHERING RADIANCE!` popup, pulsing windup aura, and high-contrast `SOVEREIGN JUDGMENT IMMINENT — DEFEND OR WARD!` banner warning), defend or raise `Barrier` / matching Elemental Wards, and verify that on the Sovereign's next turn it unleashes `SOVEREIGN JUDGMENT!` (`1.45×` active-element AoE damage across all living allies) before entering its 2-turn cooldown.
- [ ] **Campaign Clear Triumph, `Astral Crown` Trophy & Camp/Save Badges:**
  - [ ] Defeat the **Sanctum Sovereign** and verify the Victory screen displays the gold **`SANCTUM RECLAIMED`** title, `Campaign Clear — The Astral Sanctum stands restored!` subtitle, `900 XP`, consumable drops (`2× Starwell Elixir`, `1× Dawnspark Balm`, `1× Moondew Phial`), and first-clear Relic **`Astral Crown`** (`+50 HP`, `+6 ATK`, `+6 DEF`, `+2 SPD`, `+20 MP`, `+25% Spirit Gain`, `+25% Spell Power`).
  - [ ] Open **Camp & Party** and confirm the **`★ SANCTUM CLEAR`** header badge appears, `Astral Crown` can be equipped in **Armory** with live stat & passive previews (`+25% Spirit Gain`, `+25% Spell Power`), and saving to Slots 1–3 tags the cleared slot with **`★ CLEAR`** (surviving New Campaign → Load Slot).
- [ ] **Pacified Post-Clear Sanctum & Boss Rematch:**
  - [ ] Return to `L_SanctumApproach` after Campaign Clear and confirm the Field HUD Threat indicator displays **`Sanctum Reclaimed ★`**, `SM_Field_ThreatSigil` stays hidden, sprinting across formerly hostile terraces builds zero Threat and never triggers roaming battles, and all 4 Milestone Guardians are gone.
  - [ ] Open **Camp → Encounters** (`4` encounters listed, `180` localized strings with zero missing keys) and rematch **Sanctum Sovereign** with `Astral Crown` equipped, confirming the rematch runs cleanly without duplicating the first-clear `Astral Crown` drop.
