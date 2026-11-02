# MapLink Configuration Reading Guide

> **Purpose:** This document teaches an AI (or a human) how to read and interpret the MapLink JSON configuration file. The config is loaded from a UFramework API endpoint and controls all mod behavior. When fed alongside the player guide, this enables an AI to answer player-facing questions about a specific server cluster's MapLink setup.

---

## Table of Contents

1. [Overview — How the Config Works](#overview--how-the-config-works)
2. [Config File Format](#config-file-format)
3. [Top-Level Fields](#top-level-fields)
4. [Servers Array](#servers-array)
5. [DepaturePoints Array](#depaturepoints-array)
6. [ArrivalPoints Array](#arrivalpoints-array)
7. [Currencies Array](#currencies-array)
8. [Putting It All Together — The Travel Chain](#putting-it-all-together--the-travel-chain)
9. [Annotated Example Config](#annotated-example-config)
10. [Common Patterns](#common-patterns)
11. [Validation Rules](#validation-rules)
12. [Tips for AI Interpretation](#tips-for-ai-interpretation)

---

## Overview — How the Config Works

MapLink stores its configuration in a **single JSON object** managed by the UFramework API. The JSON is stored under the global key `"MapLink"`. When a server starts (or every ~90 seconds), it loads this config from the API.

The config defines:
- **Which servers** are in the cluster
- **Where departure points** are located in the world
- **Where arrival points** spawn players
- **What currencies** can be used for payment
- **How much travel costs**
- **Protection durations** after arrival

All servers in a cluster share the **same** config file. The config is the **single source of truth** for the entire MapLink system.

---

## Config File Format

The config is a JSON object. Here is the **schema** with all fields:

```json
{
  "ConfigVersion": "0",
  "Servers": [ ... ],
  "ArrivalPoints": [ ... ],
  "DepaturePoints": [ ... ],
  "Currencies": [ ... ],
  "LogLevel_File": 3,
  "LogLevel_API": 2
}
```

> **Note:** The spelling "Depature" (missing an 'r') is intentional in the codebase. Do not correct it — it is the actual field name used by the mod.

---

## Top-Level Fields

| Field | Type | Default | Description |
|---|---|---|---|
| `ConfigVersion` | string | `"0"` | Internal version tracker. The mod compares this against its code version and re-saves if needed. |
| `LogLevel_File` | int | `3` | Server-side file logging verbosity. 0=Errors only, 1=Verbose, 2=Info, 3=Debug. |
| `LogLevel_API` | int | `2` | API-side logging verbosity. Same scale as above. |
| `Servers` | array | — | List of all servers in the cluster. |
| `ArrivalPoints` | array | — | List of all arrival point definitions. |
| `DepaturePoints` | array | — | List of all departure point definitions. |
| `Currencies` | array | — | List of all currency definitions. |

**Not in JSON but set in code:**
| Constant | Value | Description |
|---|---|---|
| `MAX_DEPATUREPOINT_DISTANCE` | `20` (meters) | Maximum distance a player can be from a `Hive_Terminal` departure point to interact with it. |
| `MAX_DEPATUREPOINTANY_DISTANCE` | `0.7` (meters) | Maximum distance for interacting with non-terminal departure objects (boats, etc.). |
| `MAPLINK_BODYCLEANUPTIME` | `60` (seconds) | Players with less than this playtime are considered fresh spawns and cleaned up on disconnect/death. |

---

## Servers Array

Each entry in `Servers` defines a server in the cluster.

```json
{
  "Name": "Server1",
  "Map": "chernarusplus",
  "IP": "192.168.1.100",
  "Port": 2302,
  "QueryPort": 27016,
  "Password": "",
  "RespawnServer": ""
}
```

| Field | Type | Default | Description |
|---|---|---|---|
| `Name` | string | — | **Unique identifier** for this server. Used throughout the config to reference this server. This is NOT the display name players see — it's an internal key. Must match the `ServerID` set in UFramework config on each server. |
| `Map` | string | — | The DayZ world name (e.g., `"chernarusplus"`, `"enoch"`, `"deerisle"`, `"namalsk"`, `"sakhal"`). Used to display a friendly map name in the UI. |
| `IP` | string | — | The IP address players connect to. Used for server redirects and Steam queries. |
| `Port` | int | `2302` | Game port for player connections. |
| `QueryPort` | int | `27016` | Steam query port for checking server status. If `0` or not set, server status checking is disabled for this server in the UI. |
| `Password` | string | `""` | Server password. If empty, no password is sent during auto-redirect. |
| `RespawnServer` | string | `\"\"` | If set, dead/unconscious players on this server are automatically redirected to this server name for respawn. If empty, players respawn normally on the current server. Special value `\"ANYBLANK\"` allows respawning on any server that has no RespawnServer set. |

### How to read `Name`

The `Name` field is the **primary key** for servers. Everywhere else in the config where you see a server reference (e.g., in spawn points or departure points), it will use this `Name` value.

**Example:** If `Name` is `"ChernarusMain"`, then spawn points will reference `"ServerName": "ChernarusMain"`.

### How RespawnServer Works

If Server A has `"RespawnServer": "ServerB"`:
- A player who is dead or unconscious tries to join Server A
- Server A checks the player's saved state → dead/unconscious → redirects to Server B
- The player spawns fresh on Server B
If Server A has `\"RespawnServer\": \"ANYBLANK\"`:
- When the player dies, they are shown a server selection menu with all servers that have no `RespawnServer` set
- The player cannot choose to respawn on their current server
- If only one eligible server exists, they are auto-redirected
This is useful for clusters where only specific servers should handle fresh spawns.

---

## DepaturePoints Array

Each entry defines **where players can start a transfer** in the game world.

```json
{
  "DisplayName": "Chernarus Docks",
  "ServerName": "ChernarusMain",
  "SafeZoneRadius": 100,
  "SafeZoneCoolDown": 30,
  "TerminalType": "Hive_Terminal",
  "Position": [6542.5, 0, 2892.3],
  "ArrivalPoints": [
    {
      "ArrivalPointName": "LivoniaPort",
      "Icon": "boat",
      "TransitionWaitTime": 5,
      "Cost": 50,
      "AcceptedCurrencyId": 0
    },
    {
      "ArrivalPointName": "NamalskDocks",
      "Icon": "boat",
      "TransitionWaitTime": 10,
      "Cost": 1,
      "AcceptedCurrencyId": 1
    }
  ]
}
```

| Field | Type | Description |
|---|---|---|
| `DisplayName` | string | The name shown at the top of the departure menu when a player interacts with this point. |
| `ServerName` | string | Which server this departure point exists on. References a `Servers[].Name`. |
| `SafeZoneRadius` | int | Radius of a safe zone around this departure point (in meters). |
| `SafeZoneCoolDown` | int | Cooldown for the safe zone (in seconds). |
| `TerminalType` | string | The DayZ class name of the object serving as the departure trigger. Common values: `"Hive_Terminal"`, `"GN_Hive_Boat"`, `"HiveStaticHeli"`. |
| `Position` | vector (array of 3 floats) | World coordinates `[X, Y, Z]` of this departure point. |
| `ArrivalPoints` | array | List of destinations reachable from this departure point. |

### ArrivalPoints (within a DepaturePoint)

Each entry in a departure point's `ArrivalPoints` array defines one **travel destination**.

| Field | Type | Description |
|---|---|---|
| `ArrivalPointName` | string | References an `ArrivalPoints[].Name` at the top level. This links the departure option to its spawn configuration. |
| `Icon` | string | Icon for the destination card. Can be: a simple name (looked up in `set:maplink_icons image:{name}`), or a full path to a `.paa`/`.edds` file, or a full `set:X image:Y` reference. |
| `TransitionWaitTime` | int | Countdown timer in seconds before the transfer executes. The player sees this countdown after clicking Transfer. |
| `Cost` | int | How many units of the specified currency this transfer costs. `0` = free. |
| `AcceptedCurrencyId` | int | Which currency is required. References a `Currencies[].ID`. |

### Reading a Departure Point — What It Means

> "From the location called **DisplayName** on server **ServerName**, a player near position **Position** can interact with a **TerminalType** object. They will see a menu with destinations for each entry in **ArrivalPoints**. Each destination costs **Cost** of currency **AcceptedCurrencyId** and has a **TransitionWaitTime** second countdown."

---

## ArrivalPoints Array

Each entry defines **a destination** and where players materialize when they arrive.

```json
{
  "Name": "LivoniaPort",
  "SpawnPoints": [
    {
      "ServerName": "LivoniaMain",
      "DisplayName": "Livonia Port",
      "ProtectionTime": 30,
      "Positions": [
        {
          "X": 3425.5,
          "Y": 0,
          "Z": 6123.8,
          "D": 180.0,
          "Radius": 15,
          "Chance": 1
        },
        {
          "X": 3450.0,
          "Y": 0,
          "Z": 6100.0,
          "D": 90.0,
          "Radius": 5,
          "Chance": 0.5
        }
      ]
    },
    {
      "ServerName": "ChernarusMain",
      "DisplayName": "Chernarus Docks — Livonia Pier",
      "ProtectionTime": 20,
      "Positions": [
        {
          "X": 6540.0,
          "Y": 0,
          "Z": 2890.0,
          "D": 0,
          "Radius": 10,
          "Chance": 1
        }
      ]
    }
  ]
}
```

| Field | Type | Description |
|---|---|---|
| `Name` | string | **Unique identifier** for this arrival point. Referenced by `DepaturePoints[].ArrivalPoints[].ArrivalPointName`. |
| `SpawnPoints` | array | One or more server-specific spawn configurations. |

### SpawnPoints (within an ArrivalPoint)

Each spawn point defines **where on a specific server** players appear.

| Field | Type | Description |
|---|---|---|
| `ServerName` | string | Which server this spawn config is for. References `Servers[].Name`. |
| `DisplayName` | string | The friendly name shown in the departure menu destination card. This is what players see as the destination name. |
| `ProtectionTime` | int | Seconds of invulnerability after arrival. `0` = no protection. |
| `Positions` | array | One or more specific spawn coordinates. |

### Positions (within a SpawnPoint)

| Field | Type | Default | Description |
|---|---|---|---|
| `X` | float | — | World X coordinate. |
| `Y` | float | — | World Y coordinate (height). If `≤ 0`, the game auto-calculates the ground/surface level. Setting to `0` is standard practice. |
| `Z` | float | — | World Z coordinate. |
| `D` | float | — | Direction/orientation in degrees (0-360). 0 = North, 90 = East, 180 = South, 270 = West. |
| `Radius` | float | `-1` | Random spawn radius. If `> 2`, a random point within this radius is chosen (avoiding water). If `≤ 2`, spawn is at exact coordinates. |
| `Chance` | float | `1` | Weighted probability when multiple positions exist. Higher = more likely. If only one position, this is ignored. |

### How Spawn Selection Works (Multiple Positions)

1. Sum all `Chance` values to get `Max`.
2. Pick a random number between 0 and `Max`.
3. Walk through positions, accumulating their `Chance` values until the random number is exceeded.
4. The selected position is used.
5. If the position has `Radius > 2`, a random point within the radius is chosen (away from center by 15-100% of radius, avoiding water).

**Example:** Two positions with Chance 1 and Chance 0.5:
- Position 1 has 1/(1+0.5) = 66.7% probability
- Position 2 has 0.5/(1+0.5) = 33.3% probability

### Key Relationship: ArrivalPoint ↔ DepaturePoint

An arrival point's `SpawnPoints` define spawn locations on **each server**. But only spawn points for **other servers** are shown in the departure menu. If you're on `ChernarusMain` and looking at arrival point "LivoniaPort", you'll only see the spawn point for `LivoniaMain` — not the one for `ChernarusMain`.

This means **each arrival point can serve as both a departure destination and a local spawn point**. The UI automatically filters.

---

## Currencies Array

Each entry defines a **payment type** with its associated in-game items.

```json
{
  "ID": 0,
  "Name": "Rubles",
  "Icon": "dollar",
  "CanUseRuinedBills": true,
  "MoneyValues": [
    { "Item": "MoneyRuble100", "Value": 100 },
    { "Item": "MoneyRuble50", "Value": 50 },
    { "Item": "MoneyRuble25", "Value": 25 },
    { "Item": "MoneyRuble10", "Value": 10 },
    { "Item": "MoneyRuble5", "Value": 5 },
    { "Item": "MoneyRuble1", "Value": 1 }
  ]
}
```

| Field | Type | Description |
|---|---|---|
| `ID` | int | **Unique identifier** for this currency. Referenced by `DepaturePoints[].ArrivalPoints[].AcceptedCurrencyId`. |
| `Name` | string | Display name (e.g., "Rubles", "Tickets", "Gold Coins"). Also used as the UFramework currency key for balance lookups. |
| `Icon` | string | Icon name or path. Simple names (e.g., `"dollar"`, `"ticket"`) are resolved to `set:maplink_money image:{name}`. Full `.paa`/`.edds` paths or `set:X image:Y` references are used as-is. |
| `CanUseRuinedBills` | bool | If `true`, items in ruined condition still count toward the player's balance. If `false`, only pristine/worn/damaged items are valid. |
| `MoneyValues` | array | Maps in-game item class names to currency values. |

### MoneyValues

| Field | Type | Description |
|---|---|---|
| `Item` | string | The exact DayZ class name of the in-game item (e.g., `"MoneyRuble100"`, `"Chernarus_Ticket"`). |
| `Value` | int | How much this item is worth in this currency. |

### How Currency Balance is Calculated

The system scans the player's **entire inventory** for items matching any `MoneyValues[].Item` class name, sums up the corresponding `Value` for each found item, and that's the player's balance in that currency.

**Example:** Player has: 1x MoneyRuble100 + 2x MoneyRuble10 + 3x MoneyRuble1 = 100 + 20 + 3 = **123 Rubles**

### How Payment is Deducted

When a transfer costs 50 Rubles, the system removes items from inventory totaling at least 50 in value. The UFramework handles the specific item removal logic.

---

## Putting It All Together — The Travel Chain

Here is how to trace a complete travel path through the config:

### Step 1: Find the Departure Point
Look at `DepaturePoints[]` for the departure location the player is at. Match by `ServerName` (the current server) and `Position` (near the player's location).

### Step 2: List Available Destinations
Read the departure point's `ArrivalPoints[]` array. Each entry is one destination button in the UI.

### Step 3: Resolve Each Destination
For each `ArrivalPoints[]` entry:
1. Look up the `ArrivalPointName` in the top-level `ArrivalPoints[]` array.
2. Within that arrival point's `SpawnPoints[]`, find entries where `ServerName` is **different** from the current server. Those are the valid destinations.
3. The `DisplayName` from the spawn point is what appears in the UI.
4. The `Cost` and `AcceptedCurrencyId` from the departure point's arrival reference determine the price.
5. The `TransitionWaitTime` determines the countdown.

### Step 4: Resolve Currency
For the `AcceptedCurrencyId`, look up the matching `Currencies[].ID` entry to find:
- What items are accepted as payment
- The icon to display
- Whether ruined items count

### Step 5: Resolve Destination Server
The spawn point's `ServerName` references `Servers[]` to get the IP, port, and map info.

### Example Trace

> Player is on server `"ChernarusMain"` near position `[6542, 0, 2892]`.

1. **DepaturePoint** with `Position` near `[6542, 0, 2892]` and `ServerName = "ChernarusMain"` → Found: "Chernarus Docks"
2. **ArrivalPoints** in this departure: `"LivoniaPort"` (Cost: 50, Currency: 0, Wait: 5s)
3. **ArrivalPoint** `"LivoniaPort"` → SpawnPoints for `"LivoniaMain"` → DisplayName: "Livonia Port", ProtectionTime: 30s
4. **Currency** ID 0 → "Rubles" → Player needs 50 rubles worth of MoneyRuble items
5. **Server** `"LivoniaMain"` → IP: x.x.x.x, Port: 2302, Map: "enoch" → Display: "Livonia"

**Result:** Player sees: "Livonia Port — Livonia — 50 [Ruble Icon] — 5s countdown — 30s protection on arrival"

---

## Annotated Example Config

```json
{
  "ConfigVersion": "0",         // Internal version — don't change manually
  "LogLevel_File": 3,           // 0=Error, 1=Verbose, 2=Info, 3=Debug
  "LogLevel_API": 2,            // Same scale, sent to UFramework API logs

  "Servers": [
    {
      "Name": "Chernarus1",         // Internal ID — used in SpawnPoints, etc.
      "Map": "chernarusplus",        // World name — determines map display name
      "IP": "10.0.0.1",             // Connect IP
      "Port": 2302,                 // Game port
      "QueryPort": 27016,           // Steam query port (0 to disable status check)
      "Password": "",               // Server password (empty = none)
      "RespawnServer": ""           // Where to redirect dead players (empty = stay)
    },
    {
      "Name": "Livonia1",
      "Map": "enoch",
      "IP": "10.0.0.2",
      "Port": 2302,
      "QueryPort": 27016,
      "Password": "",
      "RespawnServer": "Chernarus1" // Dead players on Livonia go to Chernarus1
    }
  ],

  "DepaturePoints": [
    {
      "DisplayName": "Chernarus Docks",         // Heading text in menu
      "ServerName": "Chernarus1",                // This point exists on Chernarus1
      "SafeZoneRadius": 50,                      // 50m safe zone around point
      "SafeZoneCoolDown": 0,
      "TerminalType": "Hive_Terminal",            // The object class to interact with
      "Position": [6542.5, 0, 2892.3],           // World position of the terminal
      "ArrivalPoints": [
        {
          "ArrivalPointName": "LivoniaDocks",     // Links to ArrivalPoints[].Name
          "Icon": "boat",                          // Icon in departure card
          "TransitionWaitTime": 5,                 // 5 second countdown
          "Cost": 50,                              // Costs 50 of currency ID 0
          "AcceptedCurrencyId": 0                  // Currency 0 = "Rubles"
        }
      ]
    },
    {
      "DisplayName": "Livonia Harbor",
      "ServerName": "Livonia1",
      "SafeZoneRadius": 50,
      "SafeZoneCoolDown": 0,
      "TerminalType": "GN_Hive_Boat",            // A boat object is the terminal
      "Position": [3425.0, 0, 6120.0],
      "ArrivalPoints": [
        {
          "ArrivalPointName": "ChernarusDocks",
          "Icon": "boat",
          "TransitionWaitTime": 5,
          "Cost": 0,                               // FREE travel back
          "AcceptedCurrencyId": 0
        }
      ]
    }
  ],

  "ArrivalPoints": [
    {
      "Name": "LivoniaDocks",                     // Unique ID for this arrival zone
      "SpawnPoints": [
        {
          "ServerName": "Livonia1",                // Spawn config for Livonia1 server
          "DisplayName": "Livonia Harbor",         // What players see in the UI
          "ProtectionTime": 30,                    // 30 seconds of god-mode on arrival
          "Positions": [
            {
              "X": 3430.0,
              "Y": 0,                              // 0 = auto-calculate ground height
              "Z": 6125.0,
              "D": 180.0,                          // Facing south
              "Radius": 15,                        // Random spawn within 15m circle
              "Chance": 1                          // 100% weight (only position)
            }
          ]
        }
      ]
    },
    {
      "Name": "ChernarusDocks",
      "SpawnPoints": [
        {
          "ServerName": "Chernarus1",
          "DisplayName": "Chernarus Docks",
          "ProtectionTime": 20,
          "Positions": [
            {
              "X": 6540.0,
              "Y": 0,
              "Z": 2890.0,
              "D": 0,                              // Facing north
              "Radius": 10,
              "Chance": 1
            }
          ]
        }
      ]
    }
  ],

  "Currencies": [
    {
      "ID": 0,                                    // Referenced by AcceptedCurrencyId
      "Name": "Rubles",                           // Display name & UFramework currency key
      "Icon": "dollar",                           // Resolves to maplink_money imageset
      "CanUseRuinedBills": true,                  // Ruined money still counts
      "MoneyValues": [
        { "Item": "MoneyRuble100", "Value": 100 },
        { "Item": "MoneyRuble50", "Value": 50 },
        { "Item": "MoneyRuble25", "Value": 25 },
        { "Item": "MoneyRuble10", "Value": 10 },
        { "Item": "MoneyRuble5", "Value": 5 },
        { "Item": "MoneyRuble1", "Value": 1 }
      ]
    },
    {
      "ID": 1,
      "Name": "Tickets",
      "Icon": "ticket",
      "CanUseRuinedBills": false,
      "MoneyValues": [
        { "Item": "Chernarus_Ticket", "Value": 1 },
        { "Item": "Livonia_Ticket", "Value": 1 }
      ]
    }
  ]
}
```

---

## Common Patterns

### Pattern: Bidirectional Travel
Most setups create departure points on **both** servers, so players can travel back and forth. The cost can differ in each direction (e.g., one way is free, the other costs money).

### Pattern: Hub Server
One server acts as a central hub with departure points to all other servers. Outlying servers only have departure points back to the hub. This creates a star topology.

### Pattern: Multiple Spawn Points
An arrival point can have multiple `Positions` with different `Chance` weights to distribute players across a larger area or create preferred landing spots.

### Pattern: Ticket-Based vs Money-Based
Some routes use `AcceptedCurrencyId: 0` (Rubles — fungible denominations), while others use `AcceptedCurrencyId: 1` (Tickets — one ticket per trip). This allows for different economic models on different routes.

### Pattern: One-Way Travel
If a departure point lists arrival points that have spawn points only on the destination server, and the destination server has no departure point back, travel is one-way.

### Pattern: Free Return
Set `Cost: 0` on the return route to allow free travel back to the original server.

### Pattern: Protection-Free Zones
Set `ProtectionTime: 0` in the spawn point to disable arrival protection. Useful for PvP-focused servers.

---

## Validation Rules

When reading a config, verify these relationships:

1. **Every `DepaturePoints[].ServerName`** must match a `Servers[].Name`.
2. **Every `DepaturePoints[].ArrivalPoints[].ArrivalPointName`** must match an `ArrivalPoints[].Name`.
3. **Every `DepaturePoints[].ArrivalPoints[].AcceptedCurrencyId`** must match a `Currencies[].ID`.
4. **Every `ArrivalPoints[].SpawnPoints[].ServerName`** must match a `Servers[].Name`.
5. **Every `Servers[].RespawnServer`** (if not empty) must match another `Servers[].Name`.
6. **Currency IDs** must be unique across all `Currencies[]` entries.
7. **Server Names** must be unique across all `Servers[]` entries.
8. **ArrivalPoint Names** must be unique across all `ArrivalPoints[]` entries.

---

## Tips for AI Interpretation

When an AI is given this guide + an actual config JSON, here's how to answer common questions:

### "Where can I travel from [location]?"
→ Find all `DepaturePoints` on the current server. For each, list their `ArrivalPoints[]` with display names, costs, and maps.

### "How much does it cost to go to [destination]?"
→ Find the departure point's `ArrivalPoints[]` entry matching that destination. Read `Cost` and `AcceptedCurrencyId`. Look up the currency to describe what items are needed.

### "What do I need to bring to travel?"
→ Look at the `AcceptedCurrencyId` for the route, find the currency, list the `MoneyValues` items and how many of each would cover the cost.

### "Is there protection when I arrive at [destination]?"
→ Find the arrival point → find the spawn point for the destination server → read `ProtectionTime`.

### "What maps/servers are in this cluster?"
→ List all `Servers[]` entries with their `Name` and `Map` (translated to friendly names).

### "Can I travel from [ServerA] to [ServerB]?"
→ Check if any `DepaturePoints` on ServerA have an `ArrivalPoint` that has a `SpawnPoint` on ServerB.

### "What happens if I die on [server]?"
→ Check that server's `RespawnServer` field. If set, explain the redirect. If empty, normal respawn.

### "How do I get tickets/money for travel?"
→ List the `MoneyValues[].Item` class names for the relevant currency. These are the in-game items players need to find or trade for. The actual spawn/loot table configuration is outside MapLink — that's server admin territory.

### Map Name Translation
When you see a `Map` value in `Servers[]`, translate it:
- `chernarusplus` / `chernarusplusgloom` → "Chernarus"
- `enoch` / `enochgloom` → "Livonia"
- `deerisle` → "Deer Isle"
- `chiemsee` → "Chiemsee"
- `rostow` → "Rostow"
- `namalsk` → "Namalsk"
- `esseker` → "Esseker"
- `sakhal` → "Sakhal"
- Anything else → Capitalize first letter
