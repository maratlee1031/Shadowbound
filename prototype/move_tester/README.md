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
      round the victim's bone from both sides. 抓頸鎖喉 (a force-choke recording, played from 1.22 s,
      where the hand is already up at throat height, so it never reaches through the victim's body
      first; the victim stands 0.66 body heights away instead of 1.2) holds the victim's neck in the
      attacker's left hand from the grab at 1.25 s until the shove at 3.5 s.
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
  飛踢 0.95×, 上勾拳 1.08×, 拳拳連擊 0.864× (0.8 of 1.08×); 落地重擊 1.14× and 劍盾跳斬 1.368×, their kinds' speed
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

## 遊玩模式 (play mode, with the phone as the controller)

To try the moves in a real match before the C++ game exists, the tester has a play mode
(`play.js`): the game's screens on top of the same fighters, moves and combat rules.

1. Double-click `prototype/run_game.bat`. It starts `prototype/server.py` (standard-library Python:
   it serves the pages and relays the phone over a WebSocket) and opens
   <http://localhost:8770/prototype/move_tester/?play>. If Windows Firewall asks, allow Python.
2. The title screen shows a QR code. Scan it with a phone on the same network; it opens the
   controller page (`prototype/phone/`). Hold the phone sideways.
3. Pick a mode with the joystick and press any attack button: 對戰電腦, 練習模式 (infinite HP, no clock, the last hit's
   result shown at the bottom, and a dummy that stands still, only blocks, or fights back), or
   雙人對戰 (needs two phones).
4. Pick each side's style, and the computer's difficulty. 擋 goes back.
5. A match is best of three 99-second rounds. The HP and energy bars and the round markers are at
   the top. The phone shows its own HP and energy, and vibrates when you hit or get hit (Android).

The controller has a floating joystick on the left half (put the thumb down anywhere and drag; 8
directions) and, on the right, the four attack buttons laid out like a PlayStation pad (□ 1, △ 2,
✕ 3, ○ 4), 擋 (held), 摔 and 大招. Every button is sent the moment it is touched. Directions are
screen directions on the phone; the game turns them into forward and back for the way the fighter
faces. The keyboard works for player 1: W A S D, U I J K = 1 2 3 4, L 擋 (held), O 摔, P 大招.

The computer opponent (`Brain` in `play.js`) picks one of its style's moves (a button and direction,
a special with its motion, a throw, or the super when it has the energy), walks into that move's
reach and throws it, keeps kombo strings going once a blow connects, follows its launchers up with a
juggle, and reads some of the player's attacks: it holds 擋 (crouching against a low) until the
attack is over. 簡單, 普通 and 困難 differ in how often it blocks, how fast it reacts, how often it
keeps a string or juggle going and how long it waits between attacks.

## Mortal Kombat-style fighting (2026-11-30)

The game now plays like Mortal Kombat 1: two characters, fast moves, kombo strings and juggles.
Measured before the change, basic attacks took a median 0.36–0.47 s to land and 0.9–1.4 s in all;
now a 1 lands in 0.1–0.17 s and a basic attack is over in about 0.5–0.7 s.

- **Two characters** (`"styles"`): 格鬥家 (boxing/MMA: the fastest punches, the most strings) and 街頭
  (street fighting: punch strings, kicks, a pistol special, the neck grab as its super). The other
  styles are gone; their moves, clips and weapons stay in the data.
- **Buttons** (`"controls"` rows `"1"` `"2"` `"3"` `"4"` `"block"` `"throw"` `"super"`; C++
  `Button::One` … `Button::Throw`): 1 front punch, 2 back punch, 3 front kick, 4 back kick, each with a
  move per direction (F, B, D: `"forward"`, `"back"`, `"down"`). Throws (摔) are free; the super costs
  energy.
- **Speed:** the moves' slow wind-ups and long recoveries were cut (their `from` and `to`), and the
  whole game plays 1.35× (`"tempo"`).
- **Kombo strings** (`"strings"`, `KomboString` in C++), written in Mortal Kombat notation, e.g.
  `{"name": "一二勾", "steps": [{"input": "1", "move": "jab", "cut": 0.235}, {"input": "2", "move": "cross",
  "cut": 0.685, "start": 0.108}, {"input": "B2", "move": "hook_head", "start": 0.208}]}`. The next input
  is taken once the step's blow has connected (hit or blocked; a whiff ends the string), and the next
  move takes over at that step's `cut` (clip time), starting at its own `start` (skipping some of its
  wind-up). Each `cut` and `start` pair was picked by comparing the two poses (hands, feet, head and
  hips) over every pair of frames, for the quickest switch that still lines up. The string's next
  blow slides in to where it connects, and blows with more of the string to come knock back only 0.3
  as far, so the string stays together.
- **Recordings cut into blows:** a clip recorded as one combo (四連拳, 拳拳連擊, 街頭連拳 A/B/C, 低踢接高踢)
  is cut into one move per blow (`fp_1`…`fp_4`, `"piece": "four_punch"`). Going on into the next piece
  continues the same recording: the move becomes the whole recording up to that blow, with its combo
  tracking, so the pieces join seamlessly.
- **Specials** (`"specials"`, `SpecialMove` in C++): a motion of the stick, then a button, e.g.
  `{"motion": "B,F", "input": "2", "move": "surprise_uppercut"}`, read from the stick's changes in the
  last 0.5 s. Free; pressing 擋 during one before its blow strengthens it (強化: 1.4× damage) for 33
  energy.
- **Block** is held: standing it stops high and mid, with the stick down (crouching) low and mid. A
  block raised 0.12 s or less before the blow is a perfect block (完美格擋): 15 energy and a shorter
  blockstun.
- **Juggles (浮空連段):** a launcher hit (`"launch"`: upward speed in body heights a second; 上勾拳,
  後手上勾拳, 衝刺上勾拳) sends the opponent up (reaction `juggled`, Knocked Out Back held in the air).
  Every blow in the air keeps it up a little longer, less each time while the air pulls harder, so a
  juggle always ends; then it falls and gets up. A connected launcher can be cancelled into the next
  attack, and while the opponent is in the air a blow inside its reach during its live frames hits
  (the head-high blows were aimed above a body lying back in the air). Tested: uppercut then 1,2,B2 /
  2,1,2 / 五連拳 gives 3–6 hits; the street fighter's uppercut then 1,1,2 gives 4.
- **Input buffer:** a press while the fighter can't act yet is remembered for 0.2 s.
- **Hit feel:** heavier blows freeze the action longer (hit stop up to 0.13 s), the camera shakes,
  a combo counter (N 連擊, total damage) shows on the hitter's side, and blows later in a combo deal
  less damage.
- Every string was run at three distances and three timings: all hits land, except where noted
  above. 拳腳連擊 was taken out: its recording's kick misses even uncut.

Other devices on the network can only load the phone page and the WebSocket; the game, the data and
`raw_assets/` are served to this PC only. A school network may block phones from reaching the PC;
then turn on the phone's hotspot and connect the PC to it. The phone page and its messages (listed
at the top of `server.py`) are meant to carry over to the C++ game, whose WebSocket server will take
the place of the relay. 離開遊玩模式 (bottom right) goes back to the tester.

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
with). The picks of 2026-11-30 are in the button tables now (five styles, see below); the
characters themselves (names, looks) are not chosen yet.

## Fighting styles and the 8-direction controls

Each fighter picks a **style** (`"styles"` in the data, `FightingStyle` in C++), with its own
stances (several, played in turn) and its own walk:

- **格鬥（拳擊／MMA）** stands in a fighting stance and walks with quick shuffle steps.
- **卡波耶拉** rocks in the ginga and moves with ginga steps; its buttons lead to capoeira kicks.
- **劍盾** carries a sword and a round shield: quicker cuts, a thrust, a Sparta kick and a shield
  charge. Its shield (舉盾) stops both high and mid attacks, with a shorter window than the other
  guards. It faces the opponent the way the actor did in the recording (`"face": "clip"`), with
  the shield out front, and stands in two shield stances.
- **爪刀** fights with a karambit (a short claw knife with a finger ring) and walks with long,
  deliberate steps. 拳 is the knife: light, heavy and slash strings, the leaping cuts, the aerial
  combo, the ground pound and a dash cut. 腳 is acrobatic kicks taken from the boxer (二連踢, 飛踢,
  跳躍內旋踢, 下劈, 旋子踢, 飛身雙腳踢). Its supers are 爪刀四連斬 and the two attacks from behind
  (背後刺殺, 背後扭頸). Its guards are the bare-handed ones.
- **街頭格鬥** fights bare-handed, with a cocky, loose swagger: it stands hands-down and leaning back
  (Mixamo's Being Cocky, Cocky Head Turn and Offensive Idle, in turn), struts in with Swagger Walk
  and backs off with a casual Walking Backwards. Punch combos and kicks. It only
  draws a pistol for a super (the gun is shown only during that move). Its supers are 抓頸鎖喉,
  側身瞄射 (one aimed shot, arm out) and 踢胯下. The other throws and shots (push, press-up throw,
  拔槍射擊, 回身射擊, ...) stay in the data without a button. Knocked down, it can come up firing: 跪姿射擊 is its
  wake-up (see below).

The great sword (大劍) has no style for now: its moves, clips and weapon stay in the data, so it
can come back as a style later.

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
  after the opponent like a combo's next blow. Pressing the same button again keeps the string
  going; it can stop after any move. Each new link was picked where the end of one move is closest
  in pose to the start of the next (hands, feet, head and hips, measured in the tester), and the
  window closes at that frame; pairs whose stances are mirror images (正蹬 → 鞭腿, 反手拳 → 左反手拳,
  the capoeira spinning kicks) were left out. Every chain lands every blow at 0.7 and 0.9 body
  heights apart. Chains:
  - 格鬥: 刺拳 → 直拳 → 勾拳; 前手刺拳 → 後手直拳 → 勾拳（打身體）; 前踢（彈踢）→ 迴旋踢 → 低掃踢.
  - 卡波耶拉: 正蹬 → 前踢 → 側踹; 外擺踢 → 後半月踢.
  - 劍盾: 劍盾內斬 ↔ 劍盾外斬; 十字斬 → 劍盾下劈 → 劍柄擊.
  - 爪刀: 輕斬 → 回斬 → 斜斬 → 收刀斬; 連劈・一 → 二 → 三; 重斬 → 重斬・二 → 三 → 終 (KinemIQ's
    slash pieces, which were recorded to follow each other); 二連踢 → 下劈 (腳).
  - 街頭格鬥: 街頭連拳B → 街頭連拳C → 打身體直拳 → 後手上勾拳 (連拳B's last punch knocks back
    only 0.12, so 連拳C still reaches); 街頭中踢 → 街頭前踢 → 低踢接高踢 (腳).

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

The combat rules in this page mirror `prototype/old_core/combat/`, which is the reference and is unit-tested in
`prototype/old_core/tests/`:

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
