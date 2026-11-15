# Silhouette Duel

*A 2D silhouette fighting game with smartphone-based control*

Final project for **Advanced Object-Oriented Programming (AOOP)**, Group 3.

## Abstract

Silhouette Duel is a real-time 2D fighting game in which the player battles computer-controlled opponents using a smartphone as the controller. By scanning a QR code displayed by the game, the player opens a browser-based gamepad (virtual joystick and action buttons) on the phone. The gamepad streams input to the game over WebSocket, so no extra hardware or app installation is needed. The project focuses on applying object-oriented design principles to a system made of loosely coupled subsystems: input handling, character state management, combat resolution, skeletal animation, AI decision-making, and visual and audio feedback.

## Objectives

1. **Single-player versus AI (core).** A campaign mode in which the player faces three AI opponents with distinct behavioural profiles: aggressive, defensive, and counter-attacking.
2. **Smartphone as controller.** A browser-based gamepad connected over a local network, with keyboard input kept as a fallback.
3. **Responsive combat feedback.** Hit stop, knockback and hit stun, screen shake, particle effects, and sound effects.
4. **Original game mechanic: *Stamina & Opening*.** Attacking, dashing, and guarding consume stamina. Running out of stamina leaves the character temporarily vulnerable (an *opening*). Guarding within 0.1 s before impact (a *perfect guard*) fully negates the damage and creates an opening for the opponent. As a result, matches reward reading the opponent's rhythm rather than pressing buttons faster.
5. **Extensible architecture.** New characters, moves, AI opponents, and effects can be added without modifying core classes.
6. **Extension goal.** Local two-player matches using two smartphones.

## System Architecture

The system follows a four-layer architecture:

- **Application layer:** game loop and scene management.
- **Game logic layer:** control and AI, characters, and combat.
- **Presentation layer:** animation, hit feedback, and UI.
- **Infrastructure layer:** networking, resource management, configuration data, SFML, and the event bus.

Each layer depends only on the layers beneath it. Combat outcomes reach the presentation layer as events, following the Observer pattern.

![Module diagram](docs/diagrams/module_diagram.png)

![Class diagram](docs/diagrams/class_diagram.png)

![Fighter state diagram](docs/diagrams/state_diagram.png)

## Object-Oriented Design

| Principle / Pattern | Application | Benefit |
|---|---|---|
| Single Responsibility | `Fighter`, `CombatSystem`, `NetworkServer`, `HUD`, … | Each class has one reason to change |
| Encapsulation | Health and stamina are private; cross-thread input passes through `InputQueue` | Prevents invalid states and race conditions |
| Dependency Inversion | `Fighter` depends only on the `IController` interface | Keyboard, phone, and AI controllers are interchangeable |
| State | `FighterState` subclasses | Replaces conditional logic; new states are new classes |
| Strategy | `IController`, `IAIStrategy` | Control source and AI behaviour can be swapped at runtime |
| Observer | `EventBus` + `IHitListener` | Decouples combat logic from effects and UI |
| Producer–Consumer | `NetworkServer` → `InputQueue` → `PhoneController` | Network latency never blocks the game loop |
| Composite | `Skeleton` / `Bone` hierarchy | Parent transforms propagate to child bones |
| Factory + Data-driven | `FighterFactory`, `MoveSet` loaded from JSON | Content changes require no recompilation |

## Technology Stack

| Component | Technology |
|---|---|
| Language | C++17 |
| Graphics, audio, input | SFML 3 |
| WebSocket server | Crow |
| Data format | JSON (nlohmann/json) |
| Phone controller | HTML / CSS / JavaScript |
| Build system | CMake, Visual Studio 2022 |

## Scope

| Category | Content |
|---|---|
| Core | Single-player campaign against three AI opponents; two playable characters; one or two stages; smartphone and keyboard control; Stamina & Opening system; complete hit feedback; menu, connection, character-select, and result screens |
| Extension | Two-player matches using two smartphones; AI difficulty levels; additional characters and weapons; automatic reconnection |

## Team and Responsibilities

Development proceeds in sequential phases, each building on the previous one.

| Member | Phase | Responsibilities |
|---|---|---|
| 李允翔 | Phase 1: core architecture and playable prototype | Interfaces and CMake setup; game loop, scene management, and event bus; fighter, state machine, combat, and stamina systems; networking and smartphone controller; AI opponents and campaign mode |
| 鄭宇辰 | Phase 2: animation, effects, and interface | Skeletal animation, motion and move data, hit feedback, audio, artwork, HUD, and menus |
| 黃雋諺 | Phase 3: balancing, testing, and delivery | Parameter balancing and AI tuning; integration testing and bug fixing; documentation; demo video |
