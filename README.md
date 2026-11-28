# NFSProStreet.FastStreet

An ASI mod for **Need for Speed: ProStreet** (v1.1) that streamlines Drag, Wheelie, and Drift events from 3 attempts down to **1 attempt** without breaking pre-race cameras, car spawns, opponent AI, or starting lights.

## Features
- **1-Attempt Drag, Wheelie & Drift:** Completes multi-heat events right after the first run while preserving rewards, points, and career stats.
- **UI Adjustments (`ChangeUIElements`):**
  - **Race Day Hub:** Visually replaces `3` with `1` in event cards and lists.
  - **Post-Race Results:** Hides `Run 1`, `Run 2`, and `Run 3` columns, keeping only the **Best** result column.
  - **Pre-Race Banners:** Replaces `ROUND 1 OF 3` with car model & HP in Drift, hides `ROUND 1 OF 3` on the matchup screen, and shows only `OPPONENT` on the Drag intro banner.

## Installation
1. Make sure you have an **ASI Loader** installed (e.g., `dinput8.dll` from Ultimate ASI Loader).
2. Extract `NFSProStreet.FastStreet.asi` and `NFSProStreet.FastStreet.ini` into your game's `scripts\` folder (or root directory).

## Configuration (`NFSProStreet.FastStreet.ini`)
```ini
[Settings]
ActivateMod = 1			// Limits Drag/Drift events to 1 attempt. (0 = Disable || 1 = Enable)
ChangeUIElements = 1		// Adjusts attempt-related UI elements. (0 = Disable || 1 = Enable)
