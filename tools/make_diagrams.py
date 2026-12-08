"""Draws the architecture diagrams in docs/diagrams/: module_diagram.png, class_diagram.png and
state_diagram.png.

Everything is laid out by hand below (boxes at fixed places, lines through fixed corners), so the
pictures stay tidy; when a class changes, change its box here and run the script again. It needs only
Pillow and the Windows fonts Segoe UI and Consolas.

    python tools/make_diagrams.py
"""
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "docs", "diagrams")
FONTS = os.path.join(os.environ.get("WINDIR", "C:/Windows"), "Fonts")
S = 2   # drawn this many times larger, then shrunk: smooth lines and letters

INK = (32, 33, 36)
GREY = (100, 104, 112)
RED = (178, 34, 34)
PURPLE = (92, 64, 160)
BLUE_TEXT = (24, 82, 150)
WHITE = (255, 255, 255)
# box colours by layer, as in the legend
SCREENS = (220, 233, 246)
PRESENT = (226, 239, 218)
CORE = (252, 228, 214)
IFACE = (255, 242, 204)
INFRA = (236, 236, 236)
PLANNED = (250, 250, 250)


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size * S)


class Canvas:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.img = Image.new("RGB", (w * S, h * S), WHITE)
        self.d = ImageDraw.Draw(self.img)

    # ---- basics, in final pixels
    def rect(self, x, y, w, h, fill=None, outline=INK, width=2, radius=0, dash=False):
        box = [x * S, y * S, (x + w) * S, (y + h) * S]
        if dash:
            if fill:
                self.d.rectangle(box, fill=fill)
            for a, b in [((x, y), (x + w, y)), ((x + w, y), (x + w, y + h)), ((x + w, y + h), (x, y + h)), ((x, y + h), (x, y))]:
                self.dashed(a, b, outline, width)
            return
        if radius:
            self.d.rounded_rectangle(box, radius * S, fill=fill, outline=outline, width=width * S)
        else:
            self.d.rectangle(box, fill=fill, outline=outline, width=width * S)

    def line(self, a, b, color=INK, width=2):
        self.d.line([a[0] * S, a[1] * S, b[0] * S, b[1] * S], fill=color, width=width * S)

    def dashed(self, a, b, color=INK, width=2, on=9, off=6):
        (x0, y0), (x1, y1) = a, b
        length = ((x1 - x0) ** 2 + (y1 - y0) ** 2) ** 0.5
        if length == 0:
            return
        ux, uy = (x1 - x0) / length, (y1 - y0) / length
        t = 0.0
        while t < length:
            e = min(t + on, length)
            self.line((x0 + ux * t, y0 + uy * t), (x0 + ux * e, y0 + uy * e), color, width)
            t += on + off

    def text(self, x, y, s, f, color=INK, anchor="la"):
        self.d.text((x * S, y * S), s, font=f, fill=color, anchor=anchor)

    def text_w(self, s, f):
        return self.d.textlength(s, font=f) / S

    def label(self, x, y, s, f, color=BLUE_TEXT):
        """text centred on (x, y) over a white patch, so it reads on top of a line"""
        w = self.text_w(s, f)
        h = f.size / S
        self.d.rectangle([(x - w / 2 - 4) * S, (y - h * 0.62) * S, (x + w / 2 + 4) * S, (y + h * 0.62) * S], fill=WHITE)
        self.text(x, y, s, f, color, "mm")

    # ---- arrow heads (at `tip`, pointing along from -> tip)
    def head(self, frm, tip, kind, color=INK):
        import math
        ang = math.atan2(tip[1] - frm[1], tip[0] - frm[0])
        def pt(back, side):
            return (tip[0] - back * math.cos(ang) - side * math.sin(ang), tip[1] - back * math.sin(ang) + side * math.cos(ang))
        if kind == "open":
            self.line(pt(16, 9), tip, color)
            self.line(pt(16, -9), tip, color)
        elif kind == "filled":
            poly = [tip, pt(14, 7), pt(14, -7)]
            self.d.polygon([(p[0] * S, p[1] * S) for p in poly], fill=color)
        elif kind == "triangle":
            poly = [tip, pt(20, 12), pt(20, -12)]
            self.d.polygon([(p[0] * S, p[1] * S) for p in poly], fill=WHITE, outline=color, width=2 * S)
        elif kind == "diamond":
            poly = [tip, pt(14, 8), pt(28, 0), pt(14, -8)]
            self.d.polygon([(p[0] * S, p[1] * S) for p in poly], fill=color)

    def path(self, pts, color=INK, dash=False, start=None, end="open", width=2):
        """a line through the corners `pts`; heads at the start (a composition's diamond) and the end"""
        for a, b in zip(pts, pts[1:]):
            (self.dashed if dash else self.line)(a, b, color, width)
        if end:
            self.head(pts[-2], pts[-1], end, color)
        if start:
            self.head(pts[1], pts[0], start, color)

    def save(self, name):
        os.makedirs(OUT, exist_ok=True)
        small = self.img.resize((self.w, self.h), Image.LANCZOS)
        small.save(os.path.join(OUT, name), optimize=True)
        print("wrote", os.path.join("docs", "diagrams", name), small.size)


TITLE = font("seguisb.ttf", 34)
NAME = font("seguisb.ttf", 21)
SMALLNAME = font("seguisb.ttf", 17)
STEREO = font("segoeui.ttf", 15)
MEMBER = font("consola.ttf", 15)
NOTE = font("segoeui.ttf", 17)
LABEL = font("segoeui.ttf", 16)
BAND = font("seguisb.ttf", 20)


# ================================================================ class diagram

class Box:
    def __init__(self, x, y, w, h):
        self.x, self.y, self.w, self.h = x, y, w, h

    @property
    def cx(self):
        return self.x + self.w / 2

    @property
    def cy(self):
        return self.y + self.h / 2

    @property
    def bottom(self):
        return self.y + self.h

    @property
    def right(self):
        return self.x + self.w


def uml(c, x, y, w, name, members=(), fill=CORE, stereo=None, planned=False, small=False):
    """a class box: «stereotype», its name, a line, its members; returns where it is"""
    line_h = 22
    if small and not members:
        h = 40
        c.rect(x, y, w, h, fill=PLANNED if planned else fill, dash=planned)
        c.text(x + w / 2, y + h / 2, name, SMALLNAME, GREY if planned else INK, "mm")
        return Box(x, y, w, h)
    name_h = 52 + (18 if stereo else 0)
    h = name_h + (len(members) * line_h + 14 if members else 0)
    c.rect(x, y, w, h, fill=PLANNED if planned else fill, dash=planned)
    yy = y + 8
    if stereo:
        c.text(x + w / 2, yy + 8, stereo, STEREO, GREY, "mm")
        yy += 18
    c.text(x + w / 2, yy + 18, name, NAME, INK, "mm")
    if members:
        c.line((x, y + name_h), (x + w, y + name_h))
        for i, m in enumerate(members):
            c.text(x + 12, y + name_h + 9 + i * line_h, m, MEMBER, INK)
    return Box(x, y, w, h)


def tree(c, parent, kids, per_row, spine_x):
    """inheritance: the parent's hollow triangle, a bar just over each row of kids, joined on the left"""
    rows = [kids[i:i + per_row] for i in range(0, len(kids), per_row)]
    bars = [row[0].y - 12 for row in rows]
    c.line((parent.cx, parent.bottom + 20), (parent.cx, bars[0]))
    c.head((parent.cx, parent.bottom + 40), (parent.cx, parent.bottom), "triangle")
    for row, bar in zip(rows, bars):
        left = spine_x if len(rows) > 1 else row[0].cx
        c.line((left, bar), (max(row[-1].cx, parent.cx), bar))
        for k in row:
            c.line((k.cx, bar), (k.cx, k.y))
    if len(rows) > 1:
        c.line((spine_x, bars[0]), (spine_x, bars[-1]))


def class_diagram():
    c = Canvas(2600, 2770)
    c.text(1300, 46, "Shadowbound: Class Diagram", TITLE, INK, "mm")
    C1, C2, C3, C4 = 40, 580, 1260, 1940   # the four columns (gaps 480-580, 1180-1260, 1860-1940)

    def band(y, h, title, color):
        c.rect(20, y, 2560, h, fill=color, outline=color, width=1)
        c.text(36, y + 12, title, BAND, GREY)

    band(90, 430, "Screens (Unreal)", (244, 248, 252))
    band(540, 720, "Fight presentation (Unreal)", (245, 250, 243))
    band(1280, 1120, "", (253, 247, 243))
    c.text(600, 1292, "Fight core (plain C++17, src/fight)", BAND, GREY)

    # ---------------- screens
    gi = uml(c, C1, 150, 440, "USDGameInstance", [
        "+ GetRoster(): FSDCharacterInfo[]",
        "+ Set / GetMatchSetup()",
        "+ Set / GetMatchResult()",
        "+ OpenScreen(screen)",
    ], INFRA, "lives across maps")
    menu = uml(c, C2, 150, 600, "ASDMenuGameMode", [
        "# CreateScreen(): USDScreenWidget*",
        "# OnMenuInput(player, input)",
        "# LoadCave(centre) / SpawnFighterLights(feet)",
        "- UpdateWarmUp(dt): black until loaded",
    ], SCREENS, "«abstract»")
    widget = uml(c, C3, 150, 600, "USDScreenWidget", [
        "# BuildLayout(root)",
        "+ OnMenuInput(player, input): bool",
        "# AddText() / AddBox() / AddRightShade()",
    ], SCREENS, "«abstract»")
    show = uml(c, C4, 150, 620, "ASDShowcaseFighter", [
        "+ SetCharacter(info, tint, faceRight, turn)",
        "+ PlayTaunt() / PlayClip(name)",
        "+ StandLookingAside(degrees)",
    ], PRESENT)
    gm_subs = [uml(c, C2 + i * 205, 440, 190, n, fill=SCREENS, small=True)
               for i, n in enumerate(["ASDTitleGameMode", "ASDSelectGameMode", "ASDResultGameMode"])]
    w_subs = [uml(c, C3 + i * 170, 440, 160, n, fill=SCREENS, small=True)
              for i, n in enumerate(["USDTitleWidget", "USDSelectWidget", "USDResultWidget", "USDPauseWidget"])]
    look = uml(c, C4, 400, 620, "USDLookAsideAnimInstance", ["+ Set(clip, rate, degrees, breathe)"], PRESENT)
    pause = uml(c, C1, 345, 440, "ASDPauseMenu", [
        "+ Resume() / Restart()",
        "+ CharacterSelect() / MainMenu()",
    ], SCREENS, "spawned by ASDFightGameMode on pause")
    tree(c, menu, gm_subs, 3, 0)
    tree(c, widget, w_subs, 4, 0)
    c.path([(pause.right - 40, pause.bottom), (pause.right - 40, 505), (w_subs[3].cx, 505), (w_subs[3].cx, w_subs[3].bottom)],
           start="diamond", end="open")
    c.path([(menu.right, 220), (widget.x, 220)], start="diamond", end="open")
    c.label(1220, 200, "Screen", LABEL, GREY)
    c.path([(menu.x, 260), (gi.right, 260)], end="open")
    c.label(530, 240, "setup,", LABEL, GREY)
    c.label(530, 282, "result", LABEL, GREY)
    c.path([(menu.right - 60, menu.y), (menu.right - 60, 122), (show.cx, 122), (show.cx, show.y)], end="open")
    c.label(1560, 122, "shows the characters on the stage", LABEL, GREY)
    c.path([(show.cx, show.bottom), (show.cx, look.y)], end="open")
    c.label(show.cx + 60, (show.bottom + look.y) / 2, "head turned", LABEL, GREY)

    # ---------------- fight presentation
    host = uml(c, C1, 600, 440, "ISDFightHost", [
        "+ GetFightStatus(): FSDFightStatus",
        "+ Add / RemoveFightObserver(o)",
        "+ StartRound() / SetFightPaused(b)",
        "+ SetExecutable(fighter, b)",
        "+ PlayIntroShot(b) / PlayVictoryShot(w)",
        "+ EndMatch(result)",
    ], IFACE, "«interface»")
    fgm = uml(c, C2, 600, 600, "ASDFightGameMode", [
        "- Library: KombatLibrary",
        "- Fight: Fight",
        "- Inputs: InputSource[2]",
        "- Fighters: ASDFighterActor[2]",
        "- FightCamera, Effects, IntroShot, VictoryShot",
        "- Events: FEvents",
        "- Observers: ISDFightObserver*[]",
        "- Run: FSDScriptedRun (test runs)",
        "+ BeginPlay(): FSDArenaStage::Build()",
        "+ Tick(dt): StepFight() at 60 Hz, ShowFight()",
    ], PRESENT)
    events = uml(c, C1, 835, 440, "FEvents", ["+ onFightEvent(e): queues it"], PRESENT, "nested in ASDFightGameMode")
    # the parts that show the fight, each a component of the GameMode
    fpart = uml(c, C1, 960, 440, "USDFightPart", [
        "+ Begin(fighters)",
        "+ Watch(fight): each new round",
    ], PRESENT, "«abstract» component")
    fparts = [uml(c, 50 + (i % 2) * 225, 1125 + (i // 2) * 70, 205, n, fill=PRESENT, small=True)
              for i, n in enumerate(["USDIntroShot", "USDVictoryShot", "USDFightCamera", "USDFightFx"])]
    tree(c, fpart, fparts, 2, 44)
    # the Unreal side's input sources (the InputSource interface is the core's)
    c.text(C4 + 310, 1150, "the players' pads, the training dummy, test runs", NOTE, GREY, "mm")
    uinputs = [uml(c, 1990 + i * 190, 1180, 175, n, fill=PRESENT, small=True)
               for i, n in enumerate(["FSDPadInput", "FSDDummyInput", "FSDScriptInput"])]
    actor = uml(c, C2, 940, 500, "ASDFighterActor", [
        "+ Setup(animFolder, mesh, tint, scale)",
        "+ HideMaterials(words)",
        "+ ShowFrame(f: Fighter)",
        "+ Present(alpha)",
    ], PRESENT)
    animi = uml(c, C2, 1150, 500, "USDAnimInstance", [], PRESENT, small=True)
    observer = uml(c, C3, 600, 600, "ISDFightObserver", [
        "+ OnRoundStarted(status)",
        "+ OnFightEvent(event, status) = 0",
    ], IFACE, "«interface»")
    hud = uml(c, C4, 600, 620, "ASDHUD", [
        "- Widget: USDFightHUDWidget",
        "- Rounds: USDRoundManager",
        "- Studio: USDPortraitStudio",
    ], PRESENT)
    hudw = uml(c, C3, 790, 280, "USDFightHUDWidget", [], PRESENT, small=True)
    rounds = uml(c, C3 + 320, 790, 280, "USDRoundManager", [], PRESENT, small=True)
    part = uml(c, C3, 900, 600, "USDHudPart", ["+ Advance(dt)", "# Draw(canvas)"], PRESENT, "«abstract»")
    names = ["USDHealthBar", "USDMeterBar", "USDComboCounter", "USDRoundClock", "USDPortrait", "USDAnnouncer"]
    parts = [uml(c, C3 + 20 + (i % 3) * 195, 1090 + (i // 3) * 70, 180, n, fill=PRESENT, small=True)
             for i, n in enumerate(names)]
    tree(c, part, parts, 3, C3 + 8)
    fate = uml(c, C4, 900, 620, "USDFateStage / USDWordBoard", [
        "the dark stage for the last calls,",
        "the words on a board behind the fighters",
    ], PRESENT)

    c.path([(fgm.x, 650), (host.right, 650)], dash=True, end="triangle")
    c.path([(fgm.right, 650), (observer.x, 650)], end="open")
    c.label(1220, 630, "notifies *", LABEL, GREY)
    c.path([(hudw.cx, hudw.y), (hudw.cx, observer.bottom)], dash=True, end="triangle")
    c.path([(rounds.cx, rounds.y), (rounds.cx, observer.bottom)], dash=True, end="triangle")
    c.path([(hud.x + 40, hud.bottom), (hud.x + 40, rounds.cy - 8), (rounds.right, rounds.cy - 8)], start="diamond", end="open")
    c.path([(hud.x + 140, hud.bottom), (hud.x + 140, 862), (hudw.right - 40, 862), (hudw.right - 40, hudw.bottom)],
           start="diamond", end="open")
    c.path([(rounds.right, rounds.cy + 10), (1900, rounds.cy + 10), (1900, 960), (fate.x, 960)], start="diamond", end="open")
    c.path([(hudw.x + 40, hudw.bottom), (hudw.x + 40, part.y)], start="diamond", end="open")
    c.label(hudw.x + 60, 862, "*", LABEL, GREY)
    c.path([(fgm.x, 852), (events.right, 852)], start="diamond", end="open")
    c.path([(fgm.x, 874), (520, 874), (520, fpart.y + 40), (fpart.right, fpart.y + 40)], start="diamond", end="open")
    c.label(fpart.right + 16, fpart.y + 18, "4", LABEL, GREY)
    c.path([(actor.cx, fgm.bottom), (actor.cx, actor.y)], start="diamond", end="open")
    c.label(actor.cx + 20, (fgm.bottom + actor.y) / 2, "2", LABEL, GREY)
    c.path([(actor.cx, actor.bottom), (actor.cx, animi.y)], end="open")
    c.label(actor.cx + 50, (actor.bottom + animi.y) / 2, "drives", LABEL, GREY)

    # ---------------- fight core
    listener = uml(c, C1, 1340, 440, "FightListener", ["+ onFightEvent(e: FightEvent) = 0"], IFACE, "«interface»")
    fevent = uml(c, C1, 1500, 440, "FightEvent", [
        "type: Hit | Block | Launch | Knockdown |",
        "  Throw | FatalBlow | Armor | FinishHim |",
        "  Fatality | KO",
        "attacker, attack, damage, combo",
        "counter, punish, x, z, hitstop",
    ], CORE, "«struct»")
    fight = uml(c, C2, 1340, 600, "Fight", [
        "- fighters_: Fighter[2]",
        "- listeners_: FightListener*[]",
        "+ step(left, right: FrameInput)",
        "+ fighter(i): Fighter",
        "+ events(): FightEvent[]",
        "+ winner(): int",
        "- keepApart() / checkHits() / resolvePaired()",
    ], CORE)
    fighter = uml(c, C2, 1680, 600, "Fighter", [
        "- data_: CharacterData&",
        "- health_, meter_",
        "- state_: unique_ptr<FighterState>",
        "+ readInput(in: FrameInput)",
        "+ update(): one frame of its state",
        "+ takeHit(hit) / takeBlock(hit)",
        "+ juggled() / pairedVictim()",
        "+ anim(): AnimFrame",
    ], CORE)
    state = uml(c, 120, 2000, 1060, "FighterState", [
        "+ enter(f) / update(f) = 0",
        "+ takeHit(f, hit): bool",
        "+ canAct() / airborne() / blocking() / juggled() ...",
        "+ liveAttack(): AttackData*",
    ], CORE, "«abstract»")
    state_names = ["NeutralState", "AttackState", "BlockState", "BlockstunState", "HitstunState",
                   "JumpState", "AirAttackState", "LandingState", "DashState", "JuggleState",
                   "KnockdownState", "PairedStartState", "PairedState", "WhiffState", "FinishHimState"]
    kids = [uml(c, 60 + (i % 5) * 225, 2220 + (i // 5) * 66, 205, n, fill=CORE, small=True)
            for i, n in enumerate(state_names)]
    tree(c, state, kids, 5, 44)
    lib = uml(c, C3, 1340, 600, "KombatLibrary", [
        "- characters_: map<id, CharacterData>",
        "- clips_: map<name, ClipInfo>",
        "+ load(kombat, clips): KombatLibrary",
        "+ character(id): CharacterData",
        "+ validate(): problems[]",
    ], CORE)
    chardata = uml(c, C3, 1600, 600, "CharacterData", [
        "id, name, mesh, meshScale",
        "base: borrows another's moves",
        "attacks, strings, specials",
        "throws, fatalBlow, fatality",
        "hideMaterials, skins[]",
    ], CORE)
    attack = uml(c, C3, 1860, 600, "AttackData / HitInfo", [
        "startup, active, recovery",
        "damage, height, hitstun, blockstun",
        "launch, knockdown, push",
    ], CORE)
    source = uml(c, C4, 1340, 620, "InputSource", [
        "+ nextInput(fight, self): FrameInput = 0",
        "+ reset()",
    ], IFACE, "«interface»")
    cpu = uml(c, C4, 1530, 620, "CpuController", [
        "- profile_: CpuProfile (easy | normal | hard)",
        "- look() / decide() / answer() / play()",
    ], CORE)
    finput = uml(c, C4, 1680, 620, "FrameInput", ["x, y: the stick (-1, 0, +1)", "held: button bits"], CORE, "«struct»")
    animf = uml(c, C4, 1840, 620, "AnimFrame", ["clip, time, serial, blend", "upper / layer clips"], CORE, "«struct»")

    # the fight GameMode owns the core
    c.path([(fgm.x + 40, fgm.bottom), (fgm.x + 40, 925)], start="diamond", end=None)
    c.path([(fgm.x + 40, 925), (550, 925), (550, 1370), (fight.x, 1370)], end="open")
    c.path([(fgm.right - 40, fgm.bottom), (fgm.right - 40, 1322), (lib.cx, 1322), (lib.cx, lib.y)], start="diamond", end="open")
    c.path([(fgm.right, 820), (1220, 820), (1220, 1300), (source.x + 40, 1300), (source.x + 40, source.y)],
           start="diamond", end="open")
    c.label(1600, 1300, "2: asks each side every frame", LABEL, GREY)
    for k in uinputs:
        c.path([(k.cx, k.bottom), (k.cx, source.y)], dash=True, end="triangle")
    c.path([(cpu.cx, cpu.y), (cpu.cx, source.bottom)], dash=True, end="triangle")
    c.path([(fight.x, 1420), (listener.right, 1420)], end="open")
    c.label(530, 1400, "notifies", LABEL, GREY)
    # FEvents, the camera and the effects all listen to the fight
    c.path([(events.x, events.cy), (30, events.cy), (30, 1312), (70, 1312), (70, listener.y)], dash=True, end="triangle")
    for k in fparts[2:]:
        c.path([(k.cx, k.bottom), (k.cx, listener.y)], dash=True, end="triangle")
    c.path([(listener.cx, listener.bottom), (listener.cx, fevent.y)], end="open", dash=True)
    c.path([(fight.cx, fight.bottom), (fight.cx, fighter.y)], start="diamond", end="open")
    c.label(fight.cx + 20, (fight.bottom + fighter.y) / 2, "2", LABEL, GREY)
    c.path([(fighter.cx, fighter.bottom), (fighter.cx, state.y)], start="diamond", end="open")
    c.label(fighter.cx + 50, (fighter.bottom + state.y) / 2, "current", LABEL, GREY)
    c.path([(lib.cx, lib.bottom), (lib.cx, chardata.y)], start="diamond", end="open")
    c.label(lib.cx + 20, (lib.bottom + chardata.y) / 2, "*", LABEL, GREY)
    c.path([(chardata.cx, chardata.bottom), (chardata.cx, attack.y)], start="diamond", end="open")
    c.label(chardata.cx + 20, (chardata.bottom + attack.y) / 2, "*", LABEL, GREY)
    c.path([(fighter.right, 1740), (chardata.x, 1740)], end="open")
    c.label(1220, 1720, "reads", LABEL, GREY)
    c.path([(state.right, 2080), (attack.cx, 2080), (attack.cx, attack.bottom)], end="open", dash=True)
    c.label(1400, 2080, "plays", LABEL, GREY)

    legend(c, 1150, 2450, ["Screens (Unreal)", "Fight presentation (Unreal)", "Fight core (C++)", "Interface"],
           [SCREENS, PRESENT, CORE, IFACE])
    c.save("class_diagram.png")


def legend(c, x, y, names, colours):
    c.rect(x, y, 1410, 290, fill=(249, 249, 250), outline=(180, 180, 185), width=1)
    c.text(x + 20, y + 16, "Legend", NAME, INK)
    rows = [("triangle", False, "Inheritance (is-a)"), ("triangle", True, "Interface realization"),
            ("diamond", False, "Composition (has-a)"), ("open", False, "Association / uses"),
            ("open", True, "Dependency")]
    for i, (kind, dash, text) in enumerate(rows):
        yy = y + 70 + i * 42
        if kind == "diamond":
            c.path([(x + 30, yy), (x + 170, yy)], start="diamond", end="open")
        else:
            c.path([(x + 30, yy), (x + 170, yy)], dash=dash, end=kind)
        c.text(x + 200, yy, text, NOTE, INK, "lm")
    for i, (n, col) in enumerate(zip(names, colours)):
        xx = x + 540 + (i % 2) * 430
        yy = y + 70 + (i // 2) * 42
        c.rect(xx, yy - 13, 48, 26, fill=col, outline=GREY, width=1)
        c.text(xx + 66, yy, n, NOTE, INK, "lm")


# ================================================================ module diagram

def module_diagram():
    c = Canvas(2400, 1760)
    c.text(1200, 50, "Shadowbound: Module Diagram (Layered Architecture)", TITLE, INK, "mm")
    bands = [
        (110, 300, "Screens", (241, 246, 251)),
        (450, 340, "Fight presentation", (244, 249, 242)),
        (830, 370, "Fight core", (252, 246, 242)),
        (1250, 300, "Data & infrastructure", (246, 246, 247)),
    ]
    for y, h, title, col in bands:
        c.rect(20, y, 2360, h, fill=col, outline=col, width=1)
        tmp = Image.new("RGBA", (int(h * S), 40 * S), (0, 0, 0, 0))
        ImageDraw.Draw(tmp).text((h * S / 2, 20 * S), title, font=BAND, fill=GREY, anchor="mm")
        tmp = tmp.rotate(90, expand=True)
        c.img.paste(tmp, (24 * S, int(y * S)), tmp)

    def mod(x, y, w, h, title, lines, outline=INK, tag=None):
        c.rect(x, y, w, h, fill=WHITE, outline=outline, radius=14)
        c.text(x + w / 2, y + 34, title, NAME, INK, "mm")
        if tag:
            c.text(x + w / 2, y + 60, tag, STEREO, GREY, "mm")
        top = y + (h + 50) / 2 - len(lines) * 13
        for i, s in enumerate(lines):
            c.text(x + w / 2, top + i * 27, s, NOTE, GREY, "mm")
        return Box(x, y, w, h)

    base = mod(110, 140, 520, 240, "Menu base", ["ASDMenuGameMode, USDScreenWidget", "cave stage, lights, lens",
                                                  "menu buttons (keys / pads)", "black until loaded"], tag="Unreal")
    title = mod(680, 140, 520, 240, "Title", ["PRESS ANY BUTTON", "Versus | Practice | Learn",
                                              "controls, how to play,", "character pages"])
    mod(1250, 140, 520, 240, "Character Select", ["7 characters, skins (Q / E)", "1P vs CPU, 1P vs 2P",
                                                  "taunt, VS, then the fight"])
    mod(1820, 140, 520, 240, "Result", ["the winner on the stage", "rounds, best combo, time",
                                        "rematch | select | menu"])
    fgm = mod(110, 490, 700, 270, "Fight GameMode", ["ASDFightGameMode (ISDFightHost)", "steps the core at 60 Hz",
                                                     "an InputSource for each side",
                                                     "parts: camera, effects, intro, victory shot", "pause menu"],
              tag="Unreal")
    actors = mod(870, 490, 640, 270, "Fighter actors", ["ASDFighterActor, USDAnimInstance", "pose each frame from AnimFrame",
                                                        "skins, size, mirrored facing", "blended between core frames"])
    hud = mod(1570, 490, 770, 270, "Fight HUD", ["ASDHUD, USDFightHUDWidget, USDHudPart", "health / meter bars, clock, combo",
                                                 "portraits, announcer, rounds (best of 3)", "dark stage, words on a board"])
    fight = mod(110, 870, 520, 300, "Fight", ["steps one frame (1/60 s)", "hits, blocks, combos, scaling",
                                              "throws, paired moves", "walls, keeping apart", "FightListener events"],
                tag="plain C++17")
    fighter = mod(680, 870, 520, 300, "Fighter + states", ["Fighter (health, meter)", "FighterState: 15 states",
                                                           "(State pattern)", "takeHit / takeBlock"])
    data = mod(1250, 870, 520, 300, "Character data", ["KombatLibrary", "CharacterData, AttackData",
                                                       "strings, specials, juggles", "base characters, skins"])
    inputs = mod(1820, 870, 520, 300, "Input sources", ["InputSource (Strategy)", "FrameInput: stick + buttons",
                                                        "CpuController: easy / normal / hard",
                                                        "pads, dummy, test runs (Unreal side)",
                                                        "asked by the Fight GameMode"])
    gi = mod(110, 1280, 520, 240, "USDGameInstance", ["roster for the menus", "match setup (characters, skins)",
                                                      "match result, OpenScreen()"], tag="Unreal, across maps")
    json = mod(680, 1280, 520, 240, "JSON data", ["data/kombat.json", "data/kombat_clips.json (measured)",
                                                  "data/showcase.json (menu texts)"])
    util = mod(1250, 1280, 520, 240, "util/Json + tests", ["own JSON reader", "tests/: core unit tests",
                                                           "build_tests.bat or CMake"])
    packs = mod(1820, 1280, 520, 240, "Unreal Content", ["character models and skins", "animation packs, cave stage",
                                                         "(not in git)"])

    c.path([(title.cx, title.bottom), (title.cx, 415), (fgm.cx + 100, 415), (fgm.cx + 100, fgm.y)], end="filled")
    c.label(title.cx - 140, 415, "OpenScreen(Fight)", LABEL, INK)
    c.path([(base.x, 330), (84, 330), (84, 1300), (gi.x, 1300)], end="filled", color=PURPLE)
    c.label(84, 1225, "setup / result", LABEL, PURPLE)
    c.path([(fgm.x + 200, fgm.bottom), (fgm.x + 200, fight.y)], end="filled")
    c.label(fgm.x + 290, 815, "step(FrameInput x 2)", LABEL, INK)
    c.path([(fight.right - 60, fight.y), (fight.right - 60, 805), (fgm.right - 120, 805), (fgm.right - 120, fgm.bottom)],
           end="filled", dash=True, color=RED)
    c.label(fight.right - 60, 830, "FightListener", LABEL, RED)
    c.path([(fgm.right - 80, fgm.y), (fgm.right - 80, 470), (hud.x + 150, 470), (hud.x + 150, hud.y)], end="filled", dash=True,
           color=RED)
    c.label(1300, 470, "ISDFightObserver", LABEL, RED)
    c.path([(fighter.cx, fighter.y), (fighter.cx, actors.bottom)], end="filled")
    c.label(fighter.cx + 70, 815, "AnimFrame", LABEL, INK)
    c.path([(fight.right, 1000), (fighter.x, 1000)], end="filled")
    c.path([(fighter.right, 1000), (data.x, 1000)], end="filled")
    c.label((fighter.right + data.x) / 2, 975, "reads", LABEL, INK)
    c.path([(data.cx - 100, data.bottom), (data.cx - 100, 1230), (json.cx, 1230), (json.cx, json.y)], end="filled")
    c.label(1120, 1230, "load", LABEL, INK)
    c.path([(data.cx + 120, data.bottom), (data.cx + 120, util.y)], end="filled")
    c.path([(actors.right - 80, actors.bottom), (actors.right - 80, 805), (2365, 805), (2365, 1240), (packs.cx, 1240),
            (packs.cx, packs.y)], end="filled", color=GREY)
    c.label(2200, 805, "models, clips", LABEL, GREY)
    c.path([(gi.right, 1400), (json.x, 1400)], end="filled")

    c.text(1200, 1600, "Solid: call / dependency (upper layers depend on lower ones).   Red dashed: events (Observer).",
           NOTE, GREY, "mm")
    c.text(1200, 1632, "Purple: data handed between screens.", NOTE, GREY, "mm")
    c.text(1200, 1690, "The fight core never includes Unreal: it is compiled into the game module and also into the unit tests.",
           NOTE, INK, "mm")
    c.save("module_diagram.png")


# ================================================================ state diagram

def state_diagram():
    import math
    c = Canvas(2500, 1620)
    c.text(1250, 46, "Fighter State Diagram (State Pattern)", TITLE, INK, "mm")
    c.text(1250, 92, "Fighter holds one FighterState at a time; each state's update() runs once a frame (1/60 s) "
                     "and may hand over to the next state.", NOTE, GREY, "mm")
    W, H = 250, 90

    class St:
        def __init__(self, cx, cy, name, sub, fill=CORE, w=W, h=H):
            self.cx, self.cy, self.w, self.h = cx, cy, w, h
            c.rect(cx - w / 2, cy - h / 2, w, h, fill=fill, radius=26)
            c.text(cx, cy - 15, name, NAME, INK, "mm")
            c.text(cx, cy + 19, sub, NOTE, GREY, "mm")

        def edge(self, dx, dy):
            """where a line from the centre in direction (dx, dy) leaves the box"""
            tx = (self.w / 2) / abs(dx) if dx else 1e9
            ty = (self.h / 2) / abs(dy) if dy else 1e9
            t = min(tx, ty)
            return self.cx + dx * t, self.cy + dy * t

    def go(a, b, text=None, side=0, t=0.5, shift=0):
        """a straight transition from a to b; `side` moves it sideways (two-way pairs), `t` where its label sits"""
        dx, dy = b.cx - a.cx, b.cy - a.cy
        n = math.hypot(dx, dy)
        px, py = -dy / n * side, dx / n * side
        p0 = a.edge(dx, dy)
        p1 = b.edge(-dx, -dy)
        p0 = (p0[0] + px, p0[1] + py)
        p1 = (p1[0] + px, p1[1] + py)
        c.path([p0, p1], end="filled")
        if text:
            x = p0[0] + (p1[0] - p0[0]) * t + px * (shift / max(abs(side), 1) if side else 0)
            y = p0[1] + (p1[1] - p0[1]) * t + py * (shift / max(abs(side), 1) if side else 0)
            c.label(x, y, text, LABEL)

    def loop(s, text, where="top"):
        if where == "top":
            x0, x1, y = s.cx + 40, s.cx + 100, s.cy - s.h / 2
            c.path([(x0, y), (x0, y - 40), (x1, y - 40), (x1, y)], end="filled")
            c.label((x0 + x1) / 2, y - 40, text, LABEL)
        else:   # left
            y0, y1, x = s.cy - 20, s.cy + 20, s.cx - s.w / 2
            c.path([(x, y0), (x - 40, y0), (x - 40, y1), (x, y1)], end="filled")
            c.label(x - 40, y1 + 24, text, LABEL)

    neutral = St(1150, 720, "Neutral", "stand, walk, crouch", w=290, h=104)
    jump = St(750, 330, "Jump", "up, forward, back")
    air = St(300, 200, "AirAttack", "jump kick, air string")
    land = St(300, 460, "Landing", "back on the floor")
    dash_ = St(380, 720, "Dash", "dash / backdash")
    attack = St(1550, 330, "Attack", "wind-up, blow, recovery")
    block = St(700, 1000, "Block", "standing / crouching")
    bstun = St(300, 1000, "Blockstun", "pushed back, guarding")
    hit = St(1950, 480, "Hitstun", "reeling from a blow")
    juggle = St(1950, 760, "Juggle", "in the air, falling")
    down = St(1950, 1040, "Knockdown", "fall, lie, get up")
    pstart = St(1550, 1200, "PairedStart", "throw / fatal blow reaches")
    paired = St(1950, 1330, "Paired", "both play one recording")
    whiff = St(1300, 1460, "Whiff", "missed the throw")
    finish = St(950, 1250, "FinishHim", "dazed at health 0", fill=(248, 212, 212))
    ko = St(500, 1250, "KO", "match over", fill=(220, 220, 220))
    anyst = St(2330, 760, "any state", "a blow lands", fill=(249, 249, 250), w=220)

    go(neutral, dash_, "double tap", side=-14, t=0.5)
    go(dash_, neutral, "ends", side=-14, t=0.5)
    go(neutral, jump, "stick up", t=0.5)
    go(jump, air, "attack", side=-12, t=0.3)
    go(air, jump, "blow ends", side=-12, t=0.3)
    go(jump, land, "lands", t=0.45)
    go(air, land, "lands", t=0.5)
    go(land, neutral, "settles", t=0.35)
    go(neutral, attack, "button / special motion", side=-14, t=0.3)
    go(attack, neutral, "recovery ends", side=-14, t=0.3)
    loop(attack, "next hit of a string, special cancel")
    go(attack, jump, "jump cancel (launcher)", t=0.5)
    go(neutral, block, "hold block", side=-14, t=0.3)
    go(block, neutral, "release", side=-14, t=0.3)
    go(block, bstun, "blocks a blow", side=-12, t=0.5)
    go(bstun, block, "stun ends", side=-12, t=0.5)
    go(anyst, hit, "normal blow", t=0.5)
    go(anyst, juggle, "launcher, air hit", t=0.5)
    go(anyst, down, "knockdown blow", t=0.5)
    go(hit, neutral, "stun ends", t=0.35)
    loop(juggle, "hit again", "left")
    go(juggle, down, "lands", t=0.5)
    go(down, neutral, "gets up (or a wake-up attack)", t=0.4)
    go(neutral, pstart, "throw / fatal blow / fatality", t=0.55)
    go(pstart, paired, "reaches the other", t=0.5)
    go(pstart, whiff, "misses", t=0.5)
    go(whiff, neutral, "recovers", t=0.3)
    go(paired, neutral, "attacker", t=0.2)
    go(paired, down, "victim", t=0.5)
    go(neutral, finish, "health 0, free to act", t=0.5)
    go(finish, ko, "any blow / time out", t=0.5)

    c.text(1250, 1570, "A fatality catches a fighter in FinishHim: it plays the victim's part in Paired, then lies KO.",
           NOTE, GREY, "mm")
    c.save("state_diagram.png")


if __name__ == "__main__":
    class_diagram()
    module_diagram()
    state_diagram()
