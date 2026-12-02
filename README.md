# NFSProStreet.FastStreet

A speedrun-focused ASI plugin for **Need for Speed: ProStreet** (v1.1) that limits Drag, Wheelie, and Drift events to **1 attempt** and sets Stage 4 part drops to **100%** where available, without breaking vanilla cameras, car spawns, opponent AI, or starting lights.

## Features
- **1-Attempt Drag & Drift:** Completes multi-heat events right after the first run while preserving rewards, points, and career stats.
- **100% Stage 4 Drops:** Sets Stage 4 drop rate to 100% in all eligible tiers (Battle Machine and React Team Sessions remain untouched).
- **UI Adjustments:** Updates Race Day Hubs, post-race results tables, and pre-race banners to match single-attempt events.

### `GuaranteedS4` Tier Coverage
- **100% Stage 4 (Modified):**
  - **Super Promotion** *(vanilla: 15%)*
  - **Showdown:** Chicago *(5%)*, Autopolis *(25%)*, Autobahnring *(35%)*
  - **King Organizations:** G-Effect, Rogue Speed, Noise Bomb, Nitrocide *(vanilla: 50%)*
  - **Bonus / DLC Race Days** *(vanilla: 25%)*
- **Vanilla (Untouched):**
  - **Battle Machine** *(0% Stage 4)*
  - **React Team Sessions** *(0% Stage 4)*
  - **Challenge Race Days** *(no part markers)*

## Installation
1. Make sure you have an **ASI Loader** installed (e.g., `dinput8.dll` from Ultimate ASI Loader).
2. Download the latest archive from **Releases** and extract `NFSProStreet.FastStreet.asi` and `NFSProStreet.FastStreet.ini` into your game's `scripts\` folder (or root directory).

## Configuration (`NFSProStreet.FastStreet.ini`)
```ini
[Settings]			// (0 = Disable || 1 = Enable)
SingleAttempt = 1		// Limits Drag/Drift events to 1 attempt.
GuaranteedS4 = 1		// Sets Stage 4 drop rate to 100% where available.
ChangeUIElements = 1		// Adjusts attempt-related UI elements.
