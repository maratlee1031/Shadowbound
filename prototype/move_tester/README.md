# Move Tester (prototype)

Plays every move in `data/moves.json` between two fighters, to check the animations and the
combat rules before they go into the game.

- **Attacker:** idle (several variations) or walk → the move → back to idle or walk, with
  cross-fades in between. Walking uses the clip's own steps (root motion), so the feet don't slide.
- **Hits are physical.** Each fighter carries **hurtboxes** (capsules on the head, torso, legs and
  upper arms). Each strike has a **hitbox** on the fist, elbow, knee, or shin and foot, or on the
  blade of a weapon (see Weapons below).
  - A hit lands on the first frame the hitbox touches a hurtbox, so it never registers before the
    bodies meet. A blade or a kick can move half a body height in one frame, so the hitbox is also
    tested along the way from the previous frame; a fast swing can't pass through a body unnoticed.
  - If the hitbox's window passes without a touch, the strike misses.
  - Tick 「顯示判定框」 to see the capsules. A yellow flash marks the contact point.
- **Defender:** when hit, it plays that hit's reaction and is driven back by the hit's `knockback`.
  - A reaction can chain several clips, for example fly back → lie face up → get up.
  - A reaction can be mirrored, so the head is knocked the way the blow sweeps.
- **Close range always connects:** if the defender stands closer than where a move's first hit
  lands, the attacker shoves it back to exactly that spot during the wind-up
  (`HitResolver::pushIntoRange`). A defender farther away is never pulled in: that is a real miss.
- **Bodies don't overlap.** Where the two bodies press together, the one pushed into slides away
  along the fighting line; the whole body moves and nothing bends, so nothing twitches.
  - The pushbox is the trunk, the head and the legs, measured with **solid capsules**: the same
    parts, but measured once per character on its skin (armour and muscle stand well out of the
    thin gameplay capsules). A fighter falling from a blow is carried back by the one charging
    in (衝刺低斬, 飛撲斬).
  - Arms are left out (a guard, a punch landing), and so are the legs of an attack still to land:
    a kick has to reach the hurtboxes inside the skin.
  - Two fighters standing or walking into each other both give way; an attacker holds its ground
    and pushes the other.
  - A roll, flip or jump (button 動) passes through the other body instead; see the controls
    below.
- **Combos:** once one hit of a multi-hit move lands, the attacker keeps the opponent where the
  next blow lands, measured from where the attacker will be by then (the clip may still step in).
  - It steps in after a knocked-back opponent. For a head shot it follows the head, even while
    the head is still snapped back.
  - When the clip steps in faster than the blows knock the opponent back (單手四連斬), a
    flinching opponent is shoved back to that spot before the blow, as for the first hit.
  - It turns its body up to 40° so each blow points at the opponent. Mocap actors don't throw
    every punch of a combo in the same direction.
- **Throws:** the defender's clip plays in lockstep with the attacker's, on the attacker's floor
  (the two were recorded on one floor; the victim is only pushed up where it would sink into it,
  so a body held overhead stays in the hands).
  - **`"mode": "shared"`:** both clips were exported in one space (Mixamo's shoulder throw).
  - **`"mode": "offset"`:** two actors recorded together, but each clip exported around its own
    origin (Mixamo's double-leg takedown, Unreal's paired animations from RamsterZ). Every exporter
    faces the actor along +Z of the clip, so the victim's origin is put back where it stood in the
    recording: `distance` body heights in front of the attacker's origin, `lateral` to its right,
    facing the attacker, turned by `yaw` degrees more (180 = grabbed from behind). Both clips then
    play rigidly together and fit each other all the way through. The numbers were found by
    measuring the bodies over the whole clip: the closest placement where they don't sink into
    each other.
  - **The grab is the first touch:** the victim's clip starts where the attacker first reaches it
    (the clinch before 踢胯下's knee, the arms round the legs in 抱腿摔), so the two clips run
    together from then on.
  - **Victim turning round:** a step's `blendIn` sets how long the victim takes to turn into the
    throw. 地獄猛摔 is grabbed from behind, so its victim turns over 0.5 s.
  - Before the grab, two trunks inside each other push the victim out.
  - **Staging** (move data, for clips that don't fit the fight by themselves):
    - `lift` lowers or raises the whole attacker for a while, eased in and out: 上挑斬 jumps half
      as high. It only has to overlap the move: starting before it means the move starts lowered,
      ending after it means the move ends lifted.
    - `hold` keeps a victim bone at the attacker's gripping bones until the release
      (`offset` = body heights in front of the attacker's chest), for a throw whose clips were
      recorded apart. `"mover": "attacker"` moves the attacker instead (in the air, so nothing
      slides), `"vertical": true` matches the height too, and `"squeeze": "legs"` closes the legs
      round the victim's bone from both sides. 抓頸鎖喉 (a force-choke recording, played from 1.0 s,
      with the victim 0.66 body heights away instead of 1.2) holds the victim's neck in the
      attacker's left hand from the grab at 1.3 s until the shove at 3.5 s.
    - `recover` plays a clip after the move instead of going straight to idle, continuing from
      where the move left the body (the karambit's own recovery after each light cut). A body left
      in the air falls to the floor under gravity first, holding the clip's first frame, then
      plays it on: 上挑斬 ends in the air and lands with KinemIQ's jump landing.
    - `rootMotion` (`[{from, to, scale, shift}]`, `RootMotionSpan` in C++; movements take it too)
      changes how far a stretch of the clip carries the body: its own travel times `scale` (衝刺低斬's
      dash, the leaps of 飛撲斬 and 飛撲兩連斬, and 魚躍翻滾's slide along the floor are shorter),
      plus `shift` body heights along the facing, eased in and out (後空翻, recorded on the spot,
      lands 0.45 body heights back).
- **Pace** (`"pace": [{from, to, rate}]`, `PaceSpan` in C++): a stretch of the clip played at its own
  speed instead of the move's `rate`. 衝刺低斬's dash plays at 0.45× while the cut after it keeps
  its speed; 爪刀四連斬 hurries through the pause before its last cut, and 飛撲斬's jump and spin
  play faster than the rest of it. The timing queries (`startupTime`, `totalTime`, …) count it.
- **Tempo** (`"tempo"` in the data, `Tempo` in C++): the whole game's speed on top of each move's
  own `rate`, applied as the library is read. Moves play at 1.14× and movements at 1.1×; a kind or
  a move has its own (`"byKind"`: the great sword's moves 1.2×, the karambit's 0.95×; `"byMove"`:
  飛踢 0.95×, 上勾拳 and 拳拳連擊 1.08×; 落地重擊 1.14× and 劍盾跳斬 1.368×, their kinds' speed
  sped up 1.2×; 飛撲斬 1.368×, the karambit's sped up 1.2× twice). 飛撲斬 also leaps forward
  only 0.455 of the clip's travel and 0.15 body heights lower (`lift`), its jump up to the first
  cut and its landing play 1.2× faster than the rest of it (`pace` 1.2), and its first cut is at
  0.61 so it still reaches the head of a bouncing defender. That cut snaps the head back with
  頭往後仰（快）, the same clip at 1.4×: with the ordinary one the head was still back when the
  second cut came, which then cut the chest. A move changes speed as a whole: its `pace` spans,
  its `recover` clip and a thrown victim's synced clip too. Guards, reactions, get-ups and walking
  keep their speed.
- **Quick follow-ups:** when a combo's next blow needs the opponent pushed back further than its
  knockback is still carrying it, the push takes over from the knockback.
- **No skating:** a body slid along the ground (knockback, blockstun pushback, the shove into range
  before a blow) never starts faster than 2 body heights a second (2.5 for a shove); a longer slide
  takes longer instead. An attacker stepping into the defender's body pushes it back at most 1.2
  body heights a second, and is stopped at the body for the rest.
- **Held on the floor:** a reaction step with `"ground": true` (`ReactionStep::keepOnFloor`) keeps
  the body's lowest point on the floor. 抓頸鎖喉's victim was recorded levitating; it stays on its
  feet instead.
- **On the floor:**
  - A downed fighter can only be hit by a stomp.
  - Getting up is quick: get-up steps and `"getups"` take a `rate` (1.3 to 1.6).
  - With 「倒地時反擊」 ticked, it uses a floor attack instead of getting up, but only one that
    reaches the attacker from the way it is lying.

Double-click `run_demo.bat`, which serves the repository root on
<http://localhost:8770/prototype/move_tester/>. The page needs the clips and the character in
`raw_assets/` (see `prototype/mocap_demo/README.md`).

Loading takes two stages:

1. The stance, walk and guard clips load first. The page is usable after about 8 seconds.
2. The moves load in the background, and each button turns on when its move is ready. Everything
   is ready after about 30 seconds.

## 角色配招 (picking each character's moves)

The 角色配招 button (top of the side panel) opens the picker (`roster.js`, `RosterBoard`), for
choosing which moves each of six characters gets before they are put on buttons and tilt
directions:

- The left column lists every move in the library, grouped by kind. Click one to watch it in the
  3D view (it cuts whatever is playing); the line above shows what it is, how fast, how hard, and
  whether it costs energy now.
- Drag a move into a character's **一般招（不耗能量）** or **大招（耗能量）** box, or click 「＋ 加入選取的招」
  under a box. A move can go to several characters; the yellow number on a move says how many have
  it, and 「只看還沒分給任何角色的」 hides those. Drag a picked move to another box to move it; × takes
  it out. The names at the top of the cards can be edited.
- A dashed move is in the other box than its current cost (a move with no cost among the 大招):
  its cost is set when the buttons are set up.
- The picks stay in this browser (`localStorage`); 匯出 JSON downloads `roster.json`
  (`{characters: [{name, normal: [{id, name}], super: [...]}]}`), 匯入 JSON reads one back, 清空
  (pressed twice) starts over.

Once the picks are settled they become each character's button table (`"styles"` controls) and a
`"characters"` entry (`CharacterData` in C++: name, title, bio, model, and the style it fights
with).

## Fighting styles and the 8-direction controls

Each fighter picks a **style** (`"styles"` in the data, `FightingStyle` in C++), with its own
stances (several, played in turn) and its own walk:

- **格鬥（拳擊／MMA）** stands in a fighting stance and walks with quick shuffle steps.
- **卡波耶拉** rocks in the ginga and moves with ginga steps; its buttons lead to capoeira kicks.
- **大劍** holds a two-handed great sword: slow, heavy cuts. It sometimes holds the sword up to block
  while standing.
- **劍盾** carries a sword and a round shield: quicker cuts, a thrust, a Sparta kick and a shield
  charge. Its shield (舉盾) stops both high and mid attacks, with a shorter window than the other
  guards. It faces the opponent the way the actor did in the recording (`"face": "clip"`), with
  the shield out front, and stands in two shield stances.
- **爪刀** fights with a karambit (a short claw knife with a finger ring) and walks with long,
  deliberate steps: light cuts (each followed by its own recovery clip), a four-cut combo, a
  rising cut, a dash cut; its supers are the leaping cuts, the aerial combo and the ground pound.
  Its guards are the bare-handed ones.
- **街頭格鬥** fights bare-handed, with a cocky, loose swagger: it stands hands-down and leaning back
  (Mixamo's Being Cocky, Cocky Head Turn and Offensive Idle, in turn), struts in with Swagger Walk
  and backs off with a casual Walking Backwards. Punch combos and kicks. It only
  draws a pistol for a super (the gun is shown only during that move). Its supers are six paired
  throws (push, groin kick, press-up throw, a choke from a distance, and two from behind: a neck
  break and a knife stab) and three single heavy shots: 拔槍射擊, 回身射擊 (spinning round to fire)
  and 側身瞄射 (one aimed shot, arm out). Knocked down, it can come up firing: 跪姿射擊 is its
  wake-up (see below).

Reach is a big advantage, so no blade is long: the great sword (0.38 body heights, but a broad,
heavy blade) and the sword of 劍盾 (0.36) are short swords, and the karambit (0.11, bent 1 radian
toward its edge: `"curve"`, with `"ring": true`) is shorter still and held in reverse
(`"reverse": true`), point down out of the little-finger side of the fist. The weapons' `blade`
lengths and widths are data.

**Shots.** A hit with a `"range"` is a shot (the pistol, `"kind": "gun"`): at its time it lands
on an opponent standing anywhere in front up to that far (4 body heights), instead of having to
touch (`HitResolver::inRange`); its `reach` is only where the tester puts the defender. A flash at
the muzzle and a streak to the target (the head, chest or legs, by its level) show it. A shot can
still be blocked or dodged like any blow of its level. A shot without a `"face"` turns the body so
the gun arm (shoulder to hand) points at the opponent.

**Mirrored moves.** `"mirror": true` plays a move's clip mirrored left ↔ right. Mixamo's Shooting
Gun fires with the left hand while the pistol is in the right: mirrored, 側身瞄射 fires with the
right hand. Its hit limbs name the limbs as played (`RightHand`).

**Wake-up (起身技).** A style's `"wakeUp"` names a super it can throw from the floor
(`FightingStyle::wakeUp`): press 大招 any time while knocked down. The get-up plays until it has
lifted the body as high as the move's first frame, and the move takes over from there. 跪姿射擊
starts on one knee (from 0.6 s of Pistol Standing To Kneeling), so it comes in at the get-up's
crouch, fires, and rises with the end of the get-up (its `recover`). It costs its energy like any
super. In the tester, its move button knocks the attacker down to show it, and 「倒地時反擊」 makes a
街頭格鬥 defender use it.

落地重擊 plays 劍盾跳斬's leap and chop, and 飛撲兩連斬 躍步斬's leap and cut (a single cut), both
with the karambit.

Blows that come down from above (下劈, the sword chops, the jump attacks, 落地重擊, 飛撲斬's
second cut) knock the head aside instead of knocking the opponent down. 飛撲斬 cuts at the head
twice: the first cut only snaps the head back (頭往後仰（快）), the second knocks it aside.

Rolls, flips and jumps (button 動) and guards (button 防) start straight away: each clip starts
where the body starts moving, or just before the guard works (0.03 s).

Which way a clip faces the opponent: a strike by where it strikes, a stance by where the hands are
held, unless `"face"` says otherwise: `"travel"` (the way it moves), `"back"` (away from where it
moves: a backward jump, or a cartwheel seen side-on), `"start"` (its starting stance) or `"clip"`
(the way the actor faced in the recording: a shield stance, a backflip on the spot). Idle clips and
guards take `"face"` too.

A style's `controls` table maps **button × direction** to a move, guard or movement. On the phone
the direction comes from the gyro tilt, in 8 sectors of 45° plus neutral (`directionFromTilt`).
A direction with nothing of its own falls back to its horizontal part, then its vertical part,
then neutral (`ControlScheme::action`). The panel shows the attacker's table as one 3×3 pad per
button, and highlights the last press.

The phone has four buttons; the fifth row is two of them pressed together:

| Button | Key | Leads to |
|---|---|---|
| 拳 | <kbd>J</kbd> | standing strikes (fists, or the weapon) |
| 腳 | <kbd>K</kbd> | standing strikes (kicks) |
| 防 | <kbd>I</kbd> | guards: blocks (neutral high, down low) and dodges on the spot (back: duck, down-back: deep duck, down-forward: drop low). A short, timed action. |
| 動 | <kbd>L</kbd> | movements (`"movements"`, `MovementData`): rolls, flips and jumps that carry the body somewhere |
| 大招 | <kbd>J</kbd>+<kbd>K</kbd> together, or <kbd>U</kbd> | supers: throws and showy moves (飛撲斬, 飛踢, …), paid for with energy; while knocked down, the style's wake-up (街頭格鬥: 跪姿射擊) |

- **Movements aren't dodges.** They give no protection: a blow that reaches the body lands and
  cuts the movement short. A body in the air or rolling low is simply out of the way of many
  blows, since hits are physical. A movement passes through the opponent's body (rolling under it,
  vaulting over it); if it ends on the far side, both turn round to face each other again.
- **Energy** (`"energy"` in the data, `EnergyMeter` in C++), the blue bar under each health bar:
  landing a blow earns its damage (a super's own blows earn nothing), stopping a blow with a guard
  or a dodge earns 10, and a guard or dodge that ends without stopping anything costs 5. A super
  costs its `"cost"` (25 to 60 of a full bar of 100); without enough energy the button does
  nothing. Every throw is a super.
- Tick 「大招不扣能量」 to try supers from the keys without energy. The move buttons in the list
  never spend energy.
- **Follow-ups (連按接招,** `"chains"`, `ChainLink` in C++): pressing a button again while a move
  is inside one of its `chains` windows (`[from, to]`, clip time) goes on into the next move when
  the window closes, skipping the rest of this one. A combo is cut into single cuts this way, each
  a move of its own, so the fighter can stop after any of them. The next cut's first blow steps in
  after the opponent like a combo's next blow. Chains so far (all on 拳):
  - 爪刀: 輕斬 → 回斬 → 斜斬 → 收刀斬; 連劈・一 → 二 → 三; 重斬 → 重斬・二 → 三 → 終 (KinemIQ's
    slash pieces, which were recorded to follow each other).
  - 劍盾: 劍盾內斬 ↔ 劍盾外斬.

  To try one: click its first move in the list, then press <kbd>J</kbd> while it plays. The move
  card (接招) shows where each one leads.

Direction keys are <kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd>, and they combine for diagonals.
Holding only left or right walks the attacker.

## Controls

| Control | Action |
|---|---|
| 攻擊方風格 / 防守方風格 | Pick each fighter's style (stance, walk, button table) |
| <kbd>W</kbd><kbd>A</kbd><kbd>S</kbd><kbd>D</kbd> + <kbd>J</kbd><kbd>K</kbd><kbd>I</kbd><kbd>L</kbd> (<kbd>J</kbd>+<kbd>K</kbd>) | The attacker's direction + 拳／腳／防／動 (大招) (see above) |
| Move buttons | Perform the move. ↑/↓ choose a move, and Enter repeats it. The 位移 row rolls, flips or jumps the attacker. |
| 防守方格擋 | Auto block or dodge (high guard, low guard, duck, …): the defender reads the attack and reacts. **時機:** on time, too early, or too late. |
| <kbd>Z</kbd> <kbd>X</kbd> <kbd>C</kbd> <kbd>V</kbd> <kbd>B</kbd> <kbd>N</kbd> <kbd>M</kbd> <kbd>,</kbd> <kbd>.</kbd> <kbd>/</kbd> <kbd>;</kbd> | The guards and dodges, in data order (turn the auto guard off first) |
| <kbd>←</kbd> / <kbd>→</kbd> | Walk the defender |
| 倒地時反擊 | The defender kicks from the floor instead of getting up (when the kick can reach), or comes up with its style's wake-up (街頭格鬥: 跪姿射擊) |
| 踩踏 | Knock the defender down first, then press it while the defender is on the floor |
| 距離 | **Auto** places the defender where the move just touches it. **Manual** leaves the fighters where they are; walk the attacker with <kbd>A</kbd>/<kbd>D</kbd>. |
| 視角 | Side view (the game's), or from behind either fighter |
| Space | Pause |
| Timeline | Startup, active frames (coloured by attack level), recovery, the defender's reaction, and the defender's guard window |

## Weapons

Weapons are data too (`"weapons"`, `WeaponData` in C++): a blade (length, width, one or both
hands) or a shield (radius, on the forearm). A style lists the weapons it carries; a move names the
weapon it strikes with (`"weapon"`), and its hits use the limb `"Weapon"`.

- **The weapon is drawn by the program.** The mocap clips only move the hands as if they held
  something, so `prototype/shared/weapons.js` builds a simple prop (blade, guard, handle, pommel;
  or a round shield) and puts it in the fist every frame. The handle runs across the knuckles, from
  the little finger to the index finger. For a two-handed weapon it runs through both fists.
- **The blade is the hitbox.** A `"Weapon"` hit uses a capsule along the blade, placed the same way
  as the prop, so what you see is what hits, plus the fist holding it (at close range the fist
  lands first; a reverse-held karambit strikes with both).
- **The handle goes through the fist:** through the middle of the curled fingers (the centre of
  all their joints), so it sits inside the hand however big the hand or the glove is.
- Weapons are visible while the fighter's style carries them, or while it does a move with one.

The clips are Mixamo's Great Sword and Sword And Shield animations, KinemIQ's one-handed sword
and shield clips (played with the karambit; its slash pieces and their recoveries too), RamsterZ's
one-handed and knife animations (the knife is a small blade prop), Mixamo's Heavy Weapon Swing for
大劍 (大劍蓄力揮), its one-handed sword and axe attacks for 劍盾 (the last cut of One Hand Sword
Combo, Stable Sword Inward and Outward Slash, and the Pro Melee Axe Pack's Horizontal, Downward,
360, combo and run-jump attacks), two axe attacks for 爪刀 (反手上撩, 迴旋低斬; the karambit's
reverse grip points the blade the other way from the axe head, so 反手上撩 faces the way the actor
did in the recording instead of by its blade), Mixamo's swagger idles and walks for 街頭格鬥 (Being Cocky, Cocky
Head Turn, Offensive Idle, Swagger Walk, Walking Backwards), and Mixamo's pistol animations (Shooting, Shooting Gun, Turning Around
To Aim Gun, Pistol Standing To Kneeling; the pistol is a prop too). KinemIQ's pistol animations are only in its paid Pro plan, so none are used.

## Guard and dodge rules (data, in `"guards"`)

Guards and dodges are short timed actions. Each one works only during its `active` window (about
0.25–0.45 s). If you act too early or too late, the hit lands.

- **Block:** the attack is stopped, but the defender is stuck briefly (blockstun). A block with an
  `impact` clip plays it during the blockstun (the shield or the great sword rocking back under the
  blow); without one the guard pose is held still.
- **Dodge** (蹲閃, 深蹲閃, 伏地閃, on the spot): nothing happens at all. A blow that passes over a
  ducking body without touching it counts as dodged too (it earns energy).

| Attack | High guard | Low guard | Ducks | Lying low |
|---|---|---|---|---|
| High | blocked | hit | evaded | evaded |
| Mid | hit | blocked | hit | evaded |
| Low | hit | hit | hit | hit |
| Throw | hit | hit | hit | hit |

Low attacks can't be blocked: jump over them (button 動). Rolls, flips and jumps are movements,
not dodges: whether a blow misses them depends only on where the body is.

Guards and dodges can start while walking: hold a direction and press <kbd>I</kbd> (attacker), or walk the defender with <kbd>←</kbd>/<kbd>→</kbd> and press its guard key.

## Adding a move

Every move is data; no code changes are needed.

1. Put the clip in `raw_assets/motions/...` and add it under `"clips"` in `data/moves.json`.
2. Find the contact frames. In the browser console, run:
   ```js
   await __mt.findHits('motions/mixamo/My Kick.fbx')
   ```
   It lists every frame where a hand, foot or knee is farthest out from the body, with its height
   and reach. For a weapon move, scan the blade instead:
   ```js
   await __mt.scanReach('gs_power', 0, 1.8, ['Weapon'], 0.05, 'great_sword')
   ```
3. Add an entry to `"moves"`:
   ```json
   { "id": "uppercut", "name": "上勾拳", "kind": "punch", "clip": "uppercut", "from": 0.1, "to": 1.2, "rate": 1.2,
     "hits": [ { "time": 0.48, "limb": "LeftHand", "reach": 0.5, "level": "high", "damage": 9,
                 "onHit": "big_uppercut", "knockback": 0.15 } ] }
   ```
   | Field | Meaning |
   |---|---|
   | `from`, `to` | Part of the clip to play, in seconds |
   | `rate` | Playback speed |
   | `time` | Frame of contact |
   | `limb` | The striking part: `LeftHand`, `RightFoot`, `RightLeg` (knee), `RightForeArm` (elbow), or `Weapon` (the blade of the move's `weapon`) |
   | `weapon` | (move) the weapon a `Weapon` hit strikes with, an id from `"weapons"` |
   | `level` | `high`, `mid`, `low` or `throw` |
   | `onHit` | A reaction id from `"reactions"` |
   | `mirror` | (hit) `true` plays the reaction mirrored |
   | `knockback` | How far the defender is driven back, in body heights |
   | `hitsDowned` | `true` for stomps |
   | `startPose`, `endPose` | `"lie_up"` for floor attacks; a move that ends lying is followed by `"getups"` |
   | `lift`, `hold`, `recover` | Staging for clips that don't fit each other (see Throws above) |
   | `pace` | Stretches of the clip played at their own speed |
   | `cost` | Energy the move costs: it is then a super (大招); every throw needs one |
   | `mirror` | (move) `true` plays the clip mirrored left ↔ right (a left-handed recording) |
   | `chains` | (move) follow-ups: `[{button, into, window: [from, to]}]` (see above) |
4. Open the tester. The console prints a table for each move:
   - **`reach`:** copy this value into `reach`.
   - **mirror hint:** whether the reaction should be mirrored.
5. Run `build_tests.bat` at the repository root. The C++ `LibraryValidator` checks the following:
   - every clip and reaction the move refers to exists;
   - the hits lie inside `from`–`to`;
   - reaction steps chain by pose and every reaction ends standing;
   - throws have a `pairing` and a synced reaction;
   - guard windows lie inside their clips, and only blocks have an `impact`;
   - moves that end lying have a get-up;
   - staging overlaps its move, `pace` spans lie inside it, and only throws hold a victim;
   - throws cost energy, and no super costs more than a full bar; the energy rules make sense;
   - movements have valid clips, and no id is both a move, a guard and a movement;
   - each style's walk is valid, each button has a neutral binding, and every binding leads to the
     right kind of action (拳／腳 → standing strikes, 防 → blocks or dodges, 動 → movements,
     大招 → moves with a cost); a style's `wakeUp` is a super that isn't a throw or a floor attack;
   - a follow-up is pressed with 拳, 腳 or 大招 inside its move's clip, into a standing strike;
   - the tempo's factors are positive and its exceptions name real moves;
   - weapons have a size, a style carries known weapons (one per hand), and a `Weapon` hit belongs
     to a move whose weapon is a blade;
   - a `vertical` hold moves the attacker, and `squeeze` is `legs` or `arms`.
6. To give the move a button, add it to a style's `controls` table.

## How it relates to the C++ code

The combat rules in this page mirror `src/combat/`, which is the reference and is unit-tested in
`tests/`:

- `MoveLibrary`, `MoveData`, `GuardData` (block or dodge), `MovementData` (roll, flip, jump),
  `HitResolver` and `LibraryValidator`.
- `EnergyMeter` and `EnergyRules` (energy for supers), `MoveData::cost()` and `MoveData::pace()`.
- `HitResolver::canHit` is the "only stomps hit a fighter on the floor" rule, and
  `HitResolver::pushIntoRange` is the close-range push.
- `FightingStyle` (stance, walk, weapons, controls) and `Controls` (`Direction`, `Button`: punch,
  kick, guard, move, super; `directionFromTilt`, `ControlScheme`). `MoveData::staging()` holds `lift`, `hold` and `recover`.
- `WeaponData` (blade or shield, its hand and shape), `MoveData::weapon()`, and
  `GuardData::impact()`.

### Where the clips come from

| Folder (`raw_assets/motions/`) | Source | Licence |
|---|---|---|
| `mixamo/` | Adobe Mixamo | free to use, the files may not be shared |
| `kinemiq/` | KinemIQ's free library (exported from its Studio, skeleton only) | CC0, or CC BY (100STYLE, ACCAD: credit the author) |
| `unreal/` | RamsterZ Free Anims Volume 1 (Fab, exported from Unreal Engine) | Fab Standard License: any engine, the files may not be shared |

Unreal exports stand along +Z and measure in centimetres; `retarget.js` turns them upright and, when
the file has no mesh, uses the file's own reference pose (not the KinemIQ mannequin's, which is in
metres). Unreal's lowercase `head` bone is recognised too. KinemIQ clips use the same bone names
but already stand along +Y; they are told apart by their size and never turned (a get-up clip
starts lying down, which would otherwise look like an Unreal skeleton lying along +Z).

The capsule hitboxes and the solid capsules are in `prototype/shared/hitboxes.js`, the weapons in
`prototype/shared/weapons.js`. The game's C++ side uses `reach` instead, measured with those
capsules. `prototype/shared/retarget.js` is the animation code: clip
loading, retargeting, mirroring and blending.
