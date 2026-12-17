# AAA Dart Feld — Rodin Gen-2.5-Max Remake & Clean UE5 Locomotion Design

- **Date:** 2026-12-16
- **Branch:** `main`
- **Scope:** Full ground-up regeneration of Dart Feld's 3D character asset using **Hyper3D Rodin `Gen-2.5-Max`** (`texture_delight=true`) from 5 strictly aligned, symmetrical 40° A-pose orthographic reference views (with dual matching 3-tiered crimson shoulder pauldrons, bare right arm below the shoulder, fully armored left arm, and approved FF7-caliber likeness with steel-blue eyes), native 89-bone **UE5 Manny** rigging + clean in-place locomotion/combat mocap (`rodin_generate_rigging` + `rodin_rigging_retarget`), removal of all legacy contrapposto Euler hacks in `prepare_dart_ue5_from_rodin.py`, UE5 re-seeding, automated test verification, and closed-loop real UE5 Metal RHI verification including **multi-frame walk & run stride contact strips**.
- **Guardrails:**
  - Preserve 100% compatibility with existing UE5 asset paths (`/Game/Characters/Dart/SKM_Dart`, `T_Dart_Atlas_{BC,N,ORM}`, 6 `M_Dart_*` materials, `DA_AnimSet_Dart` with all 28 clips, `DA_Hero_Dart` with all 7 canonical *Legend of Dragoon* Additions, `weapon_r` + `weapon_back` sockets).
  - Do **not** modify `Config/DefaultEngine.ini`, Seles Village environment assets, or `BattleCore` pure-C++ rules.
  - **Hyper3D Rodin URL Security:** Never record, commit, or expose signed `files[].url` download links — ONLY record permanent `display_url` (`https://hyper3d.ai/workspace/rodin/<generation_id>`).

---

## 1. Root-Cause Diagnosis of Previous Dart Issues

1. **Asymmetric Narrow Rest Pose:** The previous Rodin sculpt (`5fd07f41-dfd6-45da-9ae8-83a90e71b55e`) had arms hanging close to belt pouches in a contrapposto hip shift. Neural skinning bled weights across the armpit/shoulder (pinching the right shoulder on raised swings) and baked permanent `+12°` hip yaw, `+4.5 cm` shoulder tilt, and `+54°` outward left-foot turnout into every retargeted clip.
2. **Crooked Leg-Twist & Spine Hacks ("Crippled / Drunk" Gait):** `prepare_dart_ue5_from_rodin.py` compensated by applying hardcoded world-Z Euler twists (`pelvis -8°/-11°`, `thigh_l -10°`, `foot_l -36°` without matching `calf_l`) and per-frame spine roll overrides across `FieldWalk`, `FieldRun`, and combat clips, twisting the left knee out of alignment with the ankle on every stride.
3. **Model & Face Fidelity:** Single-pass earlier-tier sculpt produced an elongated gaunt face, green-shifted projected face patch, chunky clay hair, and pitted armor.

---

## 2. Pillar 1 — 5-Reference Symmetrical 40° A-Pose Input & Rodin `Gen-2.5-Max`

- **Approved Visual Design:** Modern AAA JRPG realism (*FF7 Remake* caliber) anchored to the user's reference sheet with one explicit armor upgrade:
  - **Dual symmetrical 3-tiered brushed dark-crimson steel shoulder pauldrons** covering both left and right shoulders.
  - **Left arm:** Full armor (3-tiered crimson pauldron + dark charcoal sleeve + crimson steel vambrace + fingerless tactical glove).
  - **Right arm:** Matching 3-tiered crimson shoulder pauldron covering the shoulder, then **bare muscular bicep/elbow** down to a dark-brown leather forearm wrap and fingerless tactical glove.
  - **Face & Hair:** Sharp angular masculine jawline, intense steel-blue eyes beneath low dark-blonde brows and woven dark-crimson headband with twin trailing tails, sweeping golden-blonde spiky hair with longer cheekbone-framing bangs.
  - **Torso & Lower Body:** High charcoal turtleneck collar, weathered brushed dark-crimson chestplate with brown leather straps, dual brown leather belts with side pouches, dark charcoal-navy cargo trousers, crimson diamond knee guards, cuffed buckled brown leather boots.
- **5 Clean Single-Subject References (Sliced & Padded on Neutral Studio Gray):**
  1. `01_front.png` — Strictly symmetrical 40° A-pose front view (squared forward boots, wide arm-to-pouch clearance, padded left/right margins).
  2. `02_left_side.png` — Clean single-boot orthographic left profile (armored arm).
  3. `03_back.png` — Strictly symmetrical 40° A-pose back view (dual pauldrons, crimson backplate, twin headband tails).
  4. `04_right_side.png` — Clean single-boot orthographic right profile (right shoulder pauldron + bare arm + leather wrap).
  5. `05_face_closeup.jpg` — Dedicated 1:1 dead-center straight-on Front Face & Bust Close-Up for razor-sharp facial anatomy, steel-blue eyes, hair, and armor detail.
- **Rodin Generation:** `rodin_generate` with `tier="Gen-2.5-Max"`, `mesh_mode="Raw"`, `texture_delight=true`, `geometry_file_format="glb"`, passing all 5 uploaded reference IDs + concise descriptive prompt. Visually inspect raw model renders in Blender before proceeding to rigging.

---

## 3. Pillar 2 — Native UE5 Manny Rigging & Clean Native Motion Batches

- **Primary Rigging (`rodin_generate_rigging`):**
  - `bone_template="human_UE"`, `export_skeleton_type="ue5"`, `skinning_method="shell"`, `in_place=true`, `geometry_file_format="fbx"`.
  - Batch 1 (10 core locomotion + stance + reaction clips):
    - `human_000089` (`walking` — 32f clean walk cycle)
    - `human_000118` (`sprint loop` — 20f native `in_place` crisp athletic sprint!)
    - `human_000029` (`jogging` — 78f natural athletic jog backup/option)
    - `human_000090` (`idle` — balanced upright hero stand)
    - `human_000025` (`happy idle` — lively upbeat athletic stand)
    - `human_000040` (`offensive idle` — dynamic fighting stance)
    - `human_000091` (`idle` — bladed side stance for Ascended/Defend)
    - `human_000044` (`run backward` — clean ReturnHome)
    - `human_000026` (`head hit` — HitLight/HitHeavy)
    - `human_000068` (`two handed sword death` — DefeatCollapse)
- **Secondary Warrior Combat Batch (`rodin_rigging_retarget` — zero credits):**
  - `human_000059` (`standing melee kick` — SlashKick)
  - `human_000015` (cheering/victory — VictoryLoop)
  - `human_000031` (`jumping` — SlashLeapSlam foundation)
  - `human_000035` (`leg sweep` — SlashSpin rotational reference)
  - `human_000165`, `human_000166`, `human_000167`, `human_000168` (warrior counter/finisher clips)
  - `human_000185` (`power walk` — brisk hero walk candidate for A/B comparison against `human_000089`)
  - `human_000067` (`two cycle sprint` — fast athletic sprint candidate for A/B comparison against `human_000118`)

---

## 4. Pillar 3 — Clean Blender → UE5 Pipeline (Zero Leg-Twist Hacks) & Real UE5 Verification

- **Clean `prepare_dart_ue5_from_rodin.py`:**
  - Strip ALL legacy contrapposto hacks (`yaw_deg`, `thigh_l_yaw_deg`, `foot_l_yaw_deg`, `foot_r_yaw_deg`, `level_shoulders`, `level_clavicles`, and `-6°/-36°` combat leg twists) from `FieldWalk`, `FieldRun`, `FieldIdle`, `RunForward`, `ReturnHome`, and combat clips.
  - Keep pure, distortion-free native Rodin UE5 locomotion for `FieldWalk` and `FieldRun` (removing only root XY travel cleanly if needed, with smooth frame-0/frame-N loop closure and proper ground height contact).
  - Support native `Gen-2.5-Max` high-resolution textures directly (only using optional face-tile boost if visual inspection warrants it; never hardcoded legacy brain paths!).
  - Update 6-slot material classifier (`assign_six_slots_and_remap_face_uvs`) so Dart's new **right crimson shoulder pauldron** (`x < -15.5`, `is_red`) is cleanly assigned to `Slot_0_CrimsonArmor` (`M_Dart_CrimsonArmor`), keeping the bare right bicep/elbow on `Slot_3_Skin`.
  - Calibrate `weapon_r` palm socket and `weapon_back` diagonal sheath cleanly to the new mesh bounds & spine.
- **Verification & Acceptance Criteria:**
  1. **Python Unit Tests:** `python3 -m unittest Content/Python/test_synth_battle_skeletal.py Content/Python/test_dart_capture.py Content/Python/test_seed_battle_content.py` — 100% pass (verifying 28 clips, 91 UE5 bones, grounded boots, zero leg-twist distortion).
  2. **Build & Idempotent UE5 Seed:** `scripts/build.sh` (0 errors, 0 warnings) + `scripts/seed-content.sh` × 2 (`SEED OK`, 0 shader errors).
  3. **Full UE5 Automation Suite:** `scripts/test.sh BattleCore+Ascendant.Game.Anim+Ascendant.Game.Content+Ascendant.Game.Battle+Ascendant.Game.Field+Ascendant.Game.Seles` — 100% pass.
  4. **Real UE5 Metal RHI Visual Verification (`scripts/capture-dart-shots.sh`):** Visually inspect ALL 8 showcase shots PLUS **multi-frame FieldWalk (4 stride frames) and FieldRun (4 stride frames) contact strips** rendered live in UE5 Metal RHI inside Seles Village — verifying sharp face/blue eyes, dual crimson pauldrons, clean bare right arm, natural upright non-limping gait, and zero shoulder pinching.
