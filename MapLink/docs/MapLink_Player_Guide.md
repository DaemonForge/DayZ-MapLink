# MapLink — Comprehensive Player Guide

> **Version:** 1.0  
> **Authors:** DaemonForge, Iceblade, Dumpgrah  

---

## Table of Contents

1. [What is MapLink?](#what-is-maplink)
2. [Core Concepts](#core-concepts)
3. [How Travel Works — Step by Step](#how-travel-works--step-by-step)
4. [Departure Points](#departure-points)
5. [Arrival Points & Spawn Positions](#arrival-points--spawn-positions)
6. [Currency & Ticket System](#currency--ticket-system)
7. [The Departure Terminal UI](#the-departure-terminal-ui)
8. [Arrival Protection (God-Mode Timer)](#arrival-protection-god-mode-timer)
9. [Player Data Persistence — What Transfers](#player-data-persistence--what-transfers)
10. [Automatic Redirects](#automatic-redirects)
11. [Fresh Spawn Handling](#fresh-spawn-handling)
12. [Third-Person Camera Persistence](#third-person-camera-persistence)
13. [Safe Zones at Departure Points](#safe-zones-at-departure-points)
14. [Server Status Display](#server-status-display)
15. [Supported Maps](#supported-maps)
16. [Ticket Items](#ticket-items)
17. [Static Props (Boats, Planks, Helicopters)](#static-props-boats-planks-helicopters)
18. [Keybinds](#keybinds)
19. [Restrictions While Protected](#restrictions-while-protected)
20. [Admin Tool Compatibility](#admin-tool-compatibility)
21. [Troubleshooting & FAQ](#troubleshooting--faq)
22. [Glossary](#glossary)

---

## What is MapLink?

**MapLink** is a DayZ mod that lets players **travel between different servers in a server cluster while keeping their full character** — inventory, health, stats, diseases, bleeding, stomach contents, and more. Think of it as a "fast travel between servers" system.

Players walk up to a **Departure Terminal** (a physical object placed in the world by the server admin), open them menu, pick a destination, optionally pay a cost, wait through a short countdown, and are seamlessly disconnected from the current server and reconnected to the destination server. When they arrive, their character is recreated exactly as it was — with all gear, health, and status effects intact.

---

## Core Concepts

| Concept | What It Means |
|---|---|
| **Server Cluster** | A group of DayZ servers that share player data through a central database. |
| **Departure Point** | A configured location in the game world where a player can begin a transfer. Tied to a specific position and (optionally) a specific object type. |
| **Arrival Point** | A named destination zone. Each arrival point can have spawn positions on one or more servers. |
| **Currency** | A payment method required for some transfers. Can be in-game money items (e.g., Rubles) or ticket items. |
| **Hive Terminal** | A specific 3D object (`Hive_Terminal`) placed in the world that acts as a departure point. Walking up to it and interacting opens the transfer menu. |
| **Protection Timer** | A temporary god-mode period after arriving on a new server, preventing damage to the traveler. |
| **Transfer Point** | An internal tag saved on your character marking which arrival point you are heading to. Used to route you to the correct spawn position. |

---

## How Travel Works — Step by Step

1. **Approach a Departure Point** — Walk up to a Hive Terminal or another configured departure object (e.g., a boat, helicopter, custom object). You must be within the configured distance (default ≤ 20 meters for terminals, ≤ 0.7 meters for other objects).

2. **Interact** — Look at the departure object and use the interact action. You will see the prompt **"Open Departure Terminal"**.

3. **Menu Opens** — The **Departure Terminal UI** appears, showing all available destinations from this departure point. Each destination card shows:
   - **Destination name** (e.g., "Chernarus Hub", "Livonia Port")
   - **Map name** (e.g., Chernarus, Livonia, Deer Isle)
   - **Cost** (if any) and the currency icon
   - **Server status** (Online/Offline, player count, queue)
   - **Transfer icon**

4. **Check Cost** — If a destination has a cost:
   - **Green cost text** = you have enough currency to travel.
   - **Red/orange cost text** = you do NOT have enough; the transfer button is dimmed and won't work.

5. **Click Transfer** — If the server is online and you can afford it, click the **Transfer** button on your chosen destination.

6. **Countdown** — A countdown timer appears on screen (configured per destination, e.g., 5 seconds, 10 seconds). You can still cancel during this countdown by clicking **Cancel**.

7. **Transfer Executes** — When the countdown hits 0:
   - Your character data (inventory, health, stats, diseases, bleeding, stomach contents, etc.) is **saved to the central database**.
   - Your **transfer point** is recorded (so the destination server knows where to spawn you).
   - The cost is **deducted** from your inventory.
   - You are **disconnected** from the current server.
   - You are **automatically reconnected** to the destination server (the main menu cutscene is skipped).

8. **Arrival** — On the destination server:
   - The server loads your saved data from the database.
   - A new player entity is created with your exact character type, gear, and stats.
   - You spawn at one of the configured **spawn positions** for your arrival point (may be randomized within a radius).
   - If a **protection timer** is configured, you receive temporary invulnerability.

9. **Protection Period** — A countdown timer appears on your HUD showing your remaining protection time. During this period:
   - You **cannot take damage**.
   - You **cannot raise your weapon**.
   - You **cannot melee/evade**.
   - You **cannot unpin grenades**.
   - You **can** commit suicide (which will end protection and kill you).
   - When the timer expires, protection is removed and normal gameplay resumes.

---

## Departure Points

A Departure Point is a **location in the game world** configured by the server admin. It has:

- **DisplayName** — The name shown at the top of the transfer menu (e.g., "Chernarus Docks").
- **ServerName** — Which server this departure point is located on.
- **Position** — Exact world coordinates (X, Y, Z).
- **TerminalType** — The class name of the object used as the departure trigger (e.g., `Hive_Terminal` for the dedicated terminal, or any other placed object).
- **SafeZoneRadius** — Radius of a safe zone around the departure point (if configured).
- **SafeZoneCoolDown** — Cooldown for the safe zone (if configured).
- **ArrivalPoints** — A list of destinations reachable from this departure point, each with:
  - **ArrivalPointName** — Reference to the arrival point definition.
  - **Icon** — The icon displayed on the destination card.
  - **TransitionWaitTime** — The countdown in seconds before the transfer executes.
  - **Cost** — How much currency the transfer costs.
  - **AcceptedCurrencyId** — Which currency type is required (e.g., 0 = Rubles, 1 = Tickets).

### How Detection Works

- **Hive Terminal objects** (`Hive_Terminal`): Detected within **20 meters** of the configured departure point position. Interaction is via a dedicated action.
- **Any other object type**: Detected within **0.7 meters** of the configured position AND the object class must match the `TerminalType`. Interaction uses a cursor-based action while looking at the object.

---

## Arrival Points & Spawn Positions

An Arrival Point defines **where players appear** when they travel to a destination. Each arrival point has:

- **Name** — A unique identifier (e.g., "ChernarusDocks", "LivoniaAirfield").
- **SpawnPoints** — An array of spawn point configurations, one per server that supports this arrival point. Each spawn point has:
  - **ServerName** — Which server this spawn config belongs to.
  - **DisplayName** — Friendly name shown in the UI.
  - **ProtectionTime** — How many seconds of arrival protection to grant (0 = no protection).
  - **Positions** — One or more spawn positions with:
    - **X, Y, Z** — World coordinates. If Y ≤ 0, the game auto-calculates the surface height.
    - **D** — Direction/orientation the player faces (compass bearing).
    - **Radius** — If > 2, the game picks a random position within this radius circle (avoiding water). If ≤ 2, players spawn at the exact coordinates.
    - **Chance** — A weighted probability for this position (used when multiple positions exist). Higher values = more likely to be chosen.

### Random Spawn Within Radius

When a spawn position has `Radius > 2`:
- A random point is picked within 85–100% of the radius distance from the center.
- The system checks up to 25 times to find land (not sea or pond).
- If all attempts land in water, the exact center position is used as fallback.
- This creates natural-looking spread around a departure area (e.g., around a dock or airfield).

---

## Currency & Ticket System

MapLink supports **multiple currency types**. Each currency has:

- **ID** — Numeric identifier (e.g., 0, 1, 2...).
- **Name** — Display name (e.g., "Rubles", "Tickets").
- **Icon** — Icon shown in the UI (can reference an imageset icon name like "dollar" or "ticket", or a full path to a .paa/.edds file).
- **CanUseRuinedBills** — Whether damaged/ruined currency items still count (applies to money-type currencies).
- **MoneyValues** — A list mapping in-game item class names to their monetary value.

### Default Currencies (from defaults)

#### Currency 0: Rubles
| Item Class Name | Value |
|---|---|
| `MoneyRuble100` | 100 |
| `MoneyRuble50` | 50 |
| `MoneyRuble25` | 25 |
| `MoneyRuble10` | 10 |
| `MoneyRuble5` | 5 |
| `MoneyRuble1` | 1 |

- **Ruined bills accepted:** Yes (by default)

#### Currency 1: Tickets
| Item Class Name | Value |
|---|---|
| `Chernarus_Ticket` | 1 |
| `Livonia_Ticket` | 1 |
| `Namalsk_Ticket` | 1 |
| `Chiemsee_Ticket` | 1 |
| `DeerIsle_Ticket` | 1 |
| `Essker_Ticket` | 1 |
| `Utes_Ticket` | 1 |

> **Note:** The server admin can configure completely custom currencies with any item classes and values. The defaults above are just the initial template.

### How Payment Works

- When you click **Transfer**, the system checks if you have enough of the required currency **in your inventory**.
- The balance is calculated by scanning your inventory for items matching the currency's `MoneyValues` item class names and summing their values.
- If you have enough, the items are removed from your inventory to cover the cost.
- If you don't have enough, the Transfer button is grayed out and won't work.
- **Free transfers** are possible — if the cost is 0, no items are needed.

---

## The Departure Terminal UI

When you interact with a departure point, the **Departure Terminal Menu** appears:

### Layout

```
┌─────────────────────────────────────────────────┐
│  [Heading: Departure Point Display Name]         │
│                                                   │
│  ┌─────────────────────────────────────────────┐ │
│  │ [Icon] Destination Name        [Map Name]   │ │
│  │ Status: Online ● 24/60    Queue: 3          │ │
│  │ Cost: 50 [$]                   [Transfer]   │ │
│  └─────────────────────────────────────────────┘ │
│                                                   │
│  ┌─────────────────────────────────────────────┐ │
│  │ [Icon] Another Destination     [Map Name]   │ │
│  │ Status: Offline ●                           │ │
│  │ Cost: FREE                     [Transfer]   │ │
│  └─────────────────────────────────────────────┘ │
│                                                   │
│                              [Cancel]             │
│─────────────────────────────────────────────────│
│  Transferring in: 5                               │
│  (countdown timer, appears after clicking Go)     │
└─────────────────────────────────────────────────┘
```

### Destination Card Elements

| Element | Description |
|---|---|
| **Icon** | A visual icon for the destination (configurable per arrival point). |
| **Destination Name** | The `DisplayName` from the spawn point configuration. |
| **Map Name** | Automatically derived from the server's world name (e.g., "enoch" → "Livonia", "chernarusplus" → "Chernarus"). |
| **Status Indicator** | Shows Online (green) or Offline (red) based on a live Steam query. Only appears if the server has a `QueryPort` configured. |
| **Player Count** | Shows current/max players (e.g., "24/60"). Only appears when server is online. |
| **Queue** | Shows number of players in queue. Only appears if queue > 0. |
| **Cost** | Shows the price and currency icon. Green text = affordable, red/orange = cannot afford. Hidden if the transfer is free. |
| **Transfer Button** | Grayed out if server is offline OR you can't afford the cost. |

### Interaction

- **Click Transfer** → Starts the countdown timer.
- **Click Cancel during countdown** → Stops the countdown, returns to the destination list.
- **Click Cancel with no countdown active** → Closes the menu entirely.
- While the menu is open, **player controls are locked** (you can't move, shoot, open inventory, etc.).
- Controls are restored when you close or leave the menu.

### Note on Destination Filtering

The menu only shows destinations on **other servers** — you won't see a destination that would send you to the server you're already on. This prevents pointless self-transfers.

---

## Arrival Protection (God-Mode Timer)

When you arrive on a new server via MapLink transfer, the server can grant you **temporary invulnerability**:

- **Duration** is configured per arrival point per server (in seconds).
- A **countdown timer widget** appears on your HUD showing remaining protection time.
- While protected:
  - You **cannot take any damage** (god-mode).
  - You **cannot raise weapons** (aim is overridden).
  - You **cannot melee attack or evade**.
  - You **cannot unpin grenades**.
- Protection ends when:
  - The timer reaches 0 (automatic).
  - You commit **suicide** (manual override — protection is removed, death proceeds).
- Protection does **NOT** end from: player movement, opening inventory, chatting, etc.

### Interaction with Other Mods

If you have admin god-mode active from supported admin tools, MapLink will **not remove god-mode** when protection expires:

- **VPP Admin Tools** — Detected and respected.
- **Zomberry Admin Tools** — Detected and respected.
- **Dr. Jones Trader** safe zones — If you're inside a Trader safe zone, god-mode stays.
- **Trader+** safe zones — If you're inside a Trader+ safe zone, god-mode stays.

---

## Player Data Persistence — What Transfers

When you travel between servers, **your entire character state is preserved**, including:

### Core Stats
- Health, Blood, Shock (overall and per damage zone)
- Whether you are unconscious
- Whether you are restrained

### Inventory
- **All items** in your inventory, attachments, and hands
- Item health, quantity, attachments on items
- Magazine ammo counts
- Nested container contents (items inside bags, vests, etc.)

### Status Effects
- **Active modifiers** (diseases, effects) and their attached time
- **Active agents** (e.g., cholera, influenza) and their counts
- **Stomach contents** (food items being digested, their stage, agents)
- **Bleeding sources** and their active time

### Character Appearance
- Character type (model)
- Life span state (beard growth stage)
- Last shaved time
- Blood type and visibility
- Bloody hands state

### Lifetime Stats
- **Time survived** (playtime)
- **Players killed**
- **Infected killed**
- **Distance traveled**
- **Longest range shot**

### Other
- Broken leg state
- 3rd-person camera state (preserved if the destination server allows 3PP)
- Player orientation (direction facing)

### What Does NOT Transfer
- **Base building ownership** — Your bases are per-server.
- **Vehicle state** — Vehicles stay on their server.
- **Map markers** — Your personal map markers are client-side.
- **Soft skills progress** — May not transfer depending on implementation.

---

## Automatic Redirects

MapLink can **automatically redirect** players in certain scenarios:

### 1. Wrong Server Detection
If you log into a server but your saved data says you were last on a different server (and you don't have an active transfer point), MapLink will:
- Show a notification: "Redirecting to the correct server — [ServerName]"
- Automatically disconnect you and reconnect you to the correct server.

### 2. Dead/Unconscious Player on Wrong Server
If your saved data shows you are dead or unconscious, and the server has a `RespawnServer` configured, MapLink will:
- Redirect you to the configured respawn server.
- You'll spawn fresh on that server.

### 3. Missing Arrival Point Configuration
If you're transferring to a server but that server doesn't have your arrival point configured, MapLink will:
- Show an error notification: "Error On Connect — This server isn't set up correctly, sending you back to your original server."
- Redirect you back to the server you came from.

---

## Fresh Spawn Handling

MapLink handles new/fresh characters specially:

- If you have played for **less than 60 seconds** on the current server and disconnect, your character is **killed and deleted** (prevents ghost characters from cluttering the database).
- If a fresh spawn dies without being killed by another player, the body is **immediately deleted** (no loot corpse left behind).
- This 60-second threshold (`MAPLINK_BODYCLEANUPTIME`) ensures that brief connections during server redirects don't leave orphan characters.

---

## Third-Person Camera Persistence

- Your 3rd-person camera preference is **saved** when you transfer.
- When you arrive on the destination server, if 3PP is **allowed** on that server, your camera mode is restored.
- If 3PP is **disabled** on the destination server, you'll be forced into 1PP regardless of your saved preference.
- Your 3PP preference is synced to the server when you open a departure terminal.

---

## Safe Zones at Departure Points

Departure points can optionally have a **safe zone** configured around them:

- **SafeZoneRadius** — Defines the radius of protection around the departure point.
- **SafeZoneCoolDown** — A cooldown period for the safe zone.

> Note: The exact behavior of departure point safe zones depends on the server configuration. Consult your specific server's rules for details.

---

## Server Status Display

The departure menu performs a **live Steam query** to check each destination server's status:

- **Online** — Shown in green, with current player count and max players.
- **Offline** — Shown in red. The Transfer button is grayed out; you cannot travel to an offline server.
- **Queue** — If players are queued, the queue count is displayed.
- If the query fails or the server doesn't have a `QueryPort` configured, the status section is hidden and the transfer button remains active (assumes online).

---

## Supported Maps

MapLink includes friendly display names for the following maps:

| World Name (internal) | Display Name |
|---|---|
| `chernarusplus` / `chernarusplusgloom` | Chernarus |
| `enoch` / `enochgloom` | Livonia |
| `deerisle` | Deer Isle |
| `chiemsee` | Chiemsee |
| `rostow` | Rostow |
| `namalsk` | Namalsk |
| `esseker` | Esseker |
| `sakhal` | Sakhal |

Any other world name will be displayed with the first letter capitalized (e.g., "mymap" → "Mymap").

---

## Ticket Items

MapLink includes physical **ticket items** that can be found, traded, or used as currency:

| Class Name | Display Name | Description |
|---|---|---|
| `Ticket_base` | (Base class — not spawnable) | Base ticket template |
| `Chernarus_Ticket` | Chernarus Ticket | "Looks like this ticket was once used to travel??" |
| `Livonia_Ticket` | Livonia Ticket | "Looks like this ticket was once used to travel??" |
| `Namalsk_Ticket` | Namalsk Ticket | "Looks like this ticket was once used to travel??" |
| `Chiemsee_Ticket` | Chiemsee Ticket | "Looks like this ticket was once used to travel??" |
| `DeerIsle_Ticket` | Deer Isle Ticket | "Looks like this ticket was once used to travel??" |
| `Essker_Ticket` | Essker Ticket | "Looks like this ticket was once used to travel??" |
| `Utes_Ticket` | Utes Ticket | "Looks like this ticket was once used to travel??" |
| `SwansIsland_Ticket` | Swans Island Ticket | "Looks like this ticket was once used to travel??" |

**Ticket properties:**
- Size: 1×2 inventory slots
- Weight: 2
- Can be used as melee weapon (very weak)
- Each has a unique texture

---

## Static Props (Boats, Planks, Helicopters)

MapLink includes decorative/functional static objects that server admins can place at departure points:

| Class Name | Description |
|---|---|
| `GN_Hive_Boat` | A static boat model (for dock-themed departure points) |
| `Hive_Small_Boarding_Plank` | Small boarding plank |
| `Hive_Medium_Boarding_Plank` | Medium boarding plank |
| `Hive_Long_Boarding_Plank` | Long boarding plank |
| `HiveStaticHeli` | Static helicopter model (for airfield-themed departure points) |

These are purely cosmetic/environmental objects that help create immersive departure areas. They are static buildings that cannot be destroyed or moved by players.

---

## Keybinds

| Key | Action |
|---|---|
| `Home` | Debug Toggle (development/admin use) |

---

## Restrictions While Protected

While under MapLink arrival protection, the following actions are **blocked**:

| Action | Blocked? |
|---|---|
| Taking damage | Yes — god-mode active |
| Raising weapons / Aiming | Yes — input override |
| Melee attacks | Yes — fight logic blocked |
| Melee evade/dodge | Yes — input override |
| Unpinning grenades | Yes — action condition blocked |
| Suicide | Allowed — removes protection first |
| Movement & sprinting | Allowed |
| Inventory management | Allowed |
| Chat | Allowed |
| Opening doors | Allowed |

---

## Admin Tool Compatibility

MapLink integrates with several popular DayZ admin tool mods:

| Mod | Integration |
|---|---|
| **VPP Admin Tools** | God-mode respected on protection removal |
| **Zomberry Admin Tools** | God-mode respected on protection removal |
| **Dr. Jones Trader** | Safe zone god-mode respected |
| **Trader+** | Safe zone god-mode respected |

This means if an admin has god-mode enabled, or a player is in a trader safe zone, MapLink will **not** accidentally remove their invulnerability when arrival protection expires.

---

## Troubleshooting & FAQ

### Q: I clicked Transfer but nothing happened
- **Check the server status** — Is the destination showing as "Online"? You cannot transfer to an offline server.
- **Check your currency** — Is the cost text green? If it's red/orange, you don't have enough items.

### Q: I got redirected to a different server when I logged in
- This is normal. MapLink tracks which server your character belongs on. If you log into the wrong server (e.g., by joining from the server browser), you'll be automatically sent to the correct one.

### Q: I spawned fresh after transferring
- If you were **dead or unconscious** when the transfer data was saved, you will spawn as a fresh character.
- If the destination server doesn't have your arrival point configured, you'll be redirected back.

### Q: What happens if my game crashes during a transfer?
- Your character data is saved to the database *before* you are disconnected from the current server. If you crash, simply launch the game and connect to the destination server. Your character will be waiting for you.

### Q: My character lost items after transfer
- MapLink saves and restores your **full inventory** including nested containers. If items are missing, it may be due to item class differences between servers (e.g., a modded item that doesn't exist on the destination server).

### Q: The protection timer appeared but I want to fight immediately
- You can **commit suicide** (F11) to end protection early, but this will kill your character. There is no other way to end protection early — wait for the timer.

### Q: Can I transfer while unconscious or restrained?
- You cannot access departure terminals while unconscious. However, if you become unconscious after saving, your unconscious state will be preserved in the database.

### Q: I keep getting killed right after spawning
- Your server may not have arrival protection configured, or it may be set to 0 seconds. Ask your server admin about the `ProtectionTime` setting.

### Q: What happens to building kits during transfer?
- Building kits (Fence Kit, Watchtower Kit, Shelter Kit, Territory Flag Kit) are **prevented from disassembling** while a transfer is in progress. This prevents potential item duplication exploits.

---

## Glossary

| Term | Definition |
|---|---|
| **Arrival Point** | A named destination where transferred players spawn. |
| **Departure Point** | A configured location where players initiate a transfer. |
| **Hive** | The collective term for a cluster of connected DayZ servers sharing player data. |
| **Hive Terminal** | A 3D object placed in the world that serves as a departure point trigger. |
| **Protection Time** | Seconds of invulnerability granted upon arrival at a new server. |
| **Query Port** | The Steam query port used to check server online status. |
| **RespawnServer** | A configured fallback server where dead players are directed. |
| **Transfer Point** | An internal marker tracking which arrival point a transferring player is headed to. |
| **Currency** | A configured payment type with associated in-game items and values. |
| **Radius (Spawn)** | The circle around a spawn position within which players are randomly placed. |
