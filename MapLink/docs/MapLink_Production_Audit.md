# MapLink Production-Readiness Audit

Date: 2026-11-02. Scope: `MapLink/` (scripts, layouts, configs, build output) against the Universal Framework (UF) sources on `P:\_UFramework` and `P:\_UFBase`. No code was changed; this is findings only.

## Verdict

Not production-ready yet. The travel path works for the happy case, but there are three classes of problems that will show up with real players:

1. **Persistence races that lose or duplicate characters** when the API is slow or down (the author's own comments acknowledge this).
2. **Client crashes from config mistakes** (null derefs on a missing arrival point, an empty world name, a bad spawn radius).
3. **Features that are configured but silently do nothing** (safe zones, ruined-bills rule, blacklist-denied RPC, several unused helpers).

Fix list, in order: §1 Critical, then §2 High. §3 and below can ship behind a config review.

## Method

- Read every script (30 files, ~3.9k lines), all five layouts, both imagesets, `config.cpp` ×3, `sampleconfig.json`, `Schema/MapLink.json`, the build output and git history.
- Read the UF code MapLink calls into: `UFConfigBase`, `UniversalRest.GlobalsLoad/Save/Log`, `UFAPIEndpoint.SteamQuery`, `UFCallback<T>`, `UNestedCallBack`, `UDBCallBack`, `UFServerStatus`, `UCurrency`, `UEntityStore`, UF `MissionServer/MissionBase/MissionGameplay`.
- DaemonForge modding tool: `validate_file` on both `config.cpp` (clean, CfgConvert exit 0), `check_class_references` (all vanilla parents found; `BuildingSuper` is engine-defined so the checker cannot see it, but vanilla scripts extend it too), `lsp_get_diagnostics` on 14 script files. The layout validator returned "Internal server error" for every layout, so layouts were reviewed by hand only. The semantic index (`search_dayz_local`) is not built on this machine.
- LSP result: zero real errors. Every reported "error" is indexer noise (generic `UJSONHandler<T>.ToString`, `array.Get(i).field`, `RPCSingleParam` overload). The "also defined in another modded version" warnings are the same files indexed twice (P: junction + global index).

---

## 1. Critical

### 1.1 Travel redirects before the save is confirmed
[PlayerBase.c:423-429](../scripts/4_World/MapLink/entities/PlayerBase.c#L423) and [PlayerBase.c:458-464](../scripts/4_World/MapLink/entities/PlayerBase.c#L458)

`UFDoTravel` charges money, sets the transfer point, fires `SavePlayerToU()` (fire-and-forget: `UF().db(PLAYER_DB).Save` with no callback), sends the redirect RPC, and kills/deletes the body 350 ms later. Nothing waits for the Save or PublicSave to return.

Failure: API slow or down at that instant → the client connects to the target server, the target loads the **previous** record (or nothing), and the player arrives with stale gear or as a fresh spawn. The old body is already deleted, so the gear is gone. Money was removed and is not refunded.

Fix shape: use the `Save(mod, oid, json, cbInstance, cbFunction)` overload, and only `SendRedirectRPC` + kill from the success callback. On error/timeout: `UFSaveTransferPoint("")`, refund, `SetAllowDamage(true)`, notify the player.

### 1.2 Login with the API unavailable spawns fresh and then overwrites the real record
[MissionServer.c:40-61](../scripts/5_Mission/MapLink/mission/MissionServer.c#L40), [MissionServer.c:16-38](../scripts/5_Mission/MapLink/mission/MissionServer.c#L16), [PlayerBase.c:103-111](../scripts/4_World/MapLink/entities/PlayerBase.c#L103)

`OnClientPrepareEvent` requests the record and bumps `preloadTimeout` to 30 s. If `LoadPlayerFromUDB` has not succeeded by the time the engine calls `OnClientNewEvent`, `UFOnClientNewEvent` finds nothing in the cache and returns false → vanilla creates a fresh character. After 60 s of playtime `OnStoreSave` → `SavePlayerToU()` overwrites the hive record with the fresh spawn. The real character is gone for good.

The comment at line 53 acknowledges this. The 30 s window reduces but does not remove it (UF REST timeout is 30 s; a `UF_TIMEOUT`/`UF_ERROR` status arrives and is simply logged).

Fix shape: track per-GUID load state (pending / ok / failed). On failed or still-pending at `OnClientNewEvent`, do **not** fall through to vanilla: kick with a "character service unavailable, try again" message (or hold them with a protected placeholder that never saves). Also treat `UF_NOTFOUND`/`UF_EMPTY` as "confirmed new player" and everything else as "unknown".

### 1.3 Arrival save failure leaves the hive lock on the old server (duplicate character)
[MissionServer.c:158](../scripts/5_Mission/MapLink/mission/MissionServer.c#L158), [PlayerBase.c:113-131](../scripts/4_World/MapLink/entities/PlayerBase.c#L113)

After spawning an arrival, `SavePlayerToU` is called 100 ms later to flip `m_Server` and the PublicSave lock (`ServerID~transferPoint`) to the new server. If that call fails, the record still says "on server A with transfer point X". Player relogs to A: `FromServerName == A` → A's local DB has the (now dead/deleted) body... but if A had not yet processed the body deletion, or the player logs to a third server C, C sees "on A, transfer point set" → bounce, while B keeps a live character. Any later save on either side wins arbitrarily.

Fix shape: same callback discipline as 1.1; retry the arrival save until it succeeds, and refuse `OnStoreSave` from a player whose arrival save has not been confirmed.

### 1.4 Random-radius spawn position has Y = 0
[ConfgClass.c:177-194](../scripts/3_Game/MapLink/ConfgClass.c#L177)

`MapLinkSpawnPointPos.Get()` for `Radius >= 2` returns `Vector(NewX, 0, NewY)` and never resolves the surface height. The deterministic path (`GetPosition()`) does `SurfaceY` when `Y <= 0`; the random path does not. Any arrival point with a radius spawns the player at sea level, under terrain on most maps → fall/kill, or in the ocean on coasts. There is also an unused local `pos` in that method.

Fix: after computing `NewX/NewY`, `return Vector(NewX, g_Game.SurfaceY(NewX, NewY), NewY)` (and honour a configured `Y > 0`).

---

## 2. High

### 2.1 Unconscious record is treated as dead → character lost or duplicated
[MissionServer.c:90-108](../scripts/5_Mission/MapLink/mission/MissionServer.c#L90), [PlayerBase.c:119-123](../scripts/4_World/MapLink/entities/PlayerBase.c#L119), [PlayerBase.c:362-374](../scripts/4_World/MapLink/entities/PlayerBase.c#L362)

`OnUnconsciousStart` saves a full record with `m_IsUnconscious = true` and clears the public lock (`""`). `UFOnClientNewEvent` then treats `IsUnconscious()` the same as dead: spawn fresh. Scenario that bites: player is unconscious when server A restarts (no `EEKilled`, so the record stays "unconscious"). They log into server B → fresh spawn → B's save overwrites the record. A's local DB still has the full character. Two characters. Vanilla kills unconscious players on **disconnect**, so this is only reachable via restart/crash, but restarts are routine.

Fix: either save `m_IsUnconscious` for information only and spawn the character (set them unconscious or at low shock on arrival), or treat an unconscious record as "locked to `m_Server`" and redirect there.

### 2.2 Client NULL crash when a departure's `ArrivalPointName` has no `ArrivalPoints` entry
[DepaturePointMenu.c:76-83](../scripts/4_World/MapLink/gui/DepaturePointMenu.c#L76)

`GetArrivalPoint(name)` returns NULL on a typo; `arrivalPoint.SpawnPoints.Count()` dereferences it. Every player who opens that terminal crashes to desktop. `Valiate()` in `Config.c` does not check this cross-reference. Add the null check and a validation rule (departure → arrival point exists → every spawn point's `ServerName` exists in `Servers`).

### 2.3 `GetNiceMapName("")` crashes
[Config.c:335](../scripts/3_Game/MapLink/Config.c#L335)

`worldName.Substring(0,1)` on an empty string throws. Reachable from `RespawnServerEntry` rows and the departure widget when a `Servers[].Map` is blank. Guard `worldName == ""`.

### 2.4 Travel does not verify the chosen server actually hosts the arrival point
[PlayerBase.c:435-465](../scripts/4_World/MapLink/entities/PlayerBase.c#L435)

`UFDoTravel(arrivalPoint, serverName)` validates the departure point distance and the arrival point's cost, then looks up `serverName` independently. A modified client can send any `serverName` from the config. The target bounces them back ("isn't set up to receive this arrival point"), but money is already gone and the body is already deleted, so the round trip costs them the fee and a relog. Validate that `arrivalPoint.SpawnPoints` contains a spawn point whose `ServerName` is the requested one.

### 2.5 `TransitionWaitTime` is enforced client-side only
[DepaturePointMenu.c InitTravel/StepCountDown](../scripts/4_World/MapLink/gui/DepaturePointMenu.c), [PlayerBase.c:391-400](../scripts/4_World/MapLink/entities/PlayerBase.c#L391)

The countdown and the "cancel if you move" logic live in the client menu; the server accepts `MAPLINK_REQUESTTRAVEL` immediately. A hacked client travels instantly from combat. If the wait is meant as an anti-combat-log measure, the server has to own the timer (start on request, complete after `TransitionWaitTime`, cancel on damage/movement).

### 2.6 Every client downloads the full config, including every server's password
[Config.c:146](../scripts/3_Game/MapLink/Config.c#L146), [MissionBase.c (UFrameworkReady)](../scripts/5_Mission/MapLink/mission/MissionBase.c)

`GetMapLinkConfig().Load()` runs on clients too, and UF's `GlobalsLoad` posts straight to the API from the client with the client token. The JSON contains `Servers[].Password`, `IP`, `QueryPort`, `ItemBlacklist`, every arrival position. Passwords must go to a client only at redirect time (which `SendRedirectRPC` already does). Either strip `Password` (and ideally positions) before clients receive it, or stop clients loading globals and sync a trimmed `MapLinkClientConfig` by RPC from the server.

---

## 3. Medium

### 3.1 Departure menu is a global `ref` that is never cleared
[MapLinkOpenOnAny.c:54-58](../scripts/4_World/MapLink/classes/UserActionsComponent/Actions/MapLinkOpenOnAny.c#L54), [ActionOpenMapLinkMenu.c:28-33](../scripts/4_World/MapLink/classes/UserActionsComponent/Actions/Instant/ActionOpenMapLinkMenu.c#L28)

`if (!m_DeparturePointMenu) m_DeparturePointMenu = EnterScriptedMenu(...)`. After the menu closes the `ref` keeps the dead menu alive; the second use of any terminal calls `SetDeparturePoint` on a hidden menu and nothing appears. Null the global in `DeparturePointMenu.OnHide()`/destructor, or always call `EnterScriptedMenu` and let `UIManager` dedupe.

### 3.2 Null-safety gaps
- [CountDownWidget.c:31,44,55,61](../scripts/3_Game/MapLink/gui/CountDownWidget.c#L31): `m_Timer.Stop()` without a null check; `Stop()` can run before `Start()` created the timer.
- [PlayerBase.c:332](../scripts/4_World/MapLink/entities/PlayerBase.c#L332): `m_MLPlayerStoreCache.Remove` in `EEKilled`; the cache is created in `MissionServer.OnMissionStart`, so a kill during mission init or on a non-`MissionServer` mission (offline/editor) NULL-crashes.
- [ConfgClass.c:110](../scripts/3_Game/MapLink/ConfgClass.c#L110): `MapLinkSpawnPoint` constructor inserts a default `Position` so a `Positions: []` in JSON still spawns at `0,0,0` if the serializer merges instead of replacing. Verify with the JSON loader; if it merges, build the default lazily.

### 3.3 Log and API flooding
- [Config.c GetDepaturePoint](../scripts/3_Game/MapLink/Config.c) `Err`s when nothing is within 20 m; [ActionOpenMapLinkMenu.c:15](../scripts/4_World/MapLink/classes/UserActionsComponent/Actions/Instant/ActionOpenMapLinkMenu.c#L15) calls it from `ActionCondition`, i.e. several times a second while a player looks at a terminal that is not in the config. Each `Err` also posts to the API (`LogLevel_API = 2`).
- [Logger.c:160](../scripts/3_Game/MapLink/Logger.c#L160) sends every INFO/ERR line to `UF().Rest().Log` from **clients** as well (UF's `Log` only guards on `ServerID`). The departure/respawn widgets log on every open.
- Defaults [Config.c:16-17](../scripts/3_Game/MapLink/Config.c#L16): file level 3 (DEBUG) and API level 2 in production. And [Config.c:49-52](../scripts/3_Game/MapLink/Config.c#L49) resets admin-chosen levels whenever `ConfigVersion != "0"`, which also fires for a config saved by a newer build.
- Recommend: API logging server-only and ERR-only by default; `GetDepaturePoint` returns NULL quietly with a `Debug`, and `ActionCondition` uses the cheaper `IsDepaturePoint`.

### 3.4 Respawn-server override edge cases
[RespawnServerMenu.c:80-140](../scripts/5_Mission/MapLink/gui/RespawnServerMenu.c#L80)

- A specific override whose target itself has a `RespawnServer` set is skipped (line 114) → empty list → silent vanilla respawn on a server the admin wanted to forbid.
- `InGameMenu.OnClick_Respawn` with exactly one eligible entry calls `RedirectTo` immediately with no confirmation; the player cannot cancel.
- `RespawnServerWidget` fail-opens the current server regardless of query result (by design, but the "Offline" label is still painted red for it).
- The server-side counterpart [MissionServer.c:97-102](../scripts/5_Mission/MapLink/mission/MissionServer.c#L97) only handles the specific-name case; `"ANYBLANK"` is a client-only concept, so a dead `ANYBLANK` player who relogs is spawned fresh on the forbidden server anyway.

### 3.5 Server status UI: contract is fine, backend value unverified
[DeparturePointWidget.c:185-231](../scripts/4_World/MapLink/gui/DeparturePointWidget.c#L185), [RespawnServerWidget.c:162-229](../scripts/5_Mission/MapLink/gui/RespawnServerWidget.c#L162)

Verified against UF: `SteamQuery` wraps `UFCallback<UFServerStatus>` → dispatches `(int cid, int status, string oid, UFServerStatus data)`, and a `Status` of `"Online"` is not in UF's switch so `status` stays `UF_SUCCESS`. MapLink's signature and check are consistent with that. What is **not** verifiable from script is that the backend really sets `Status = "Online"` (UF's own `UFStatus` uses `"Online"` for Discord/OpenAI, which suggests yes). The recent "watchdog" commits chase a callback that never fires; candidates to test in order: (a) `UJSONHandler<UFServerStatus>.FromString` failing on a field type mismatch → `UF_JSONERROR` with `data == null` (this *does* reach the callback and lands in the "Unknown" branch), (b) the widget being destroyed before the response (UF's weak ref drops it silently with an `OnSuccess dropped` log), (c) client token not accepted on the `ServerQuery/Status` route (4xx → `UF_CLIENTERROR`, also reaches the callback). A truly silent callback therefore points at (b) or at the REST request never completing. Both widgets fail **open** (`m_ServerOnline = true`) on error/timeout, so players can pay to travel to an offline server; they get bounced back and keep their gear, but lose the fee.

### 3.6 Blacklist matching over-matches
[ServerData.c:36-50](../scripts/3_Game/MapLink/ServerData.c#L36)

`lowerType.Contains(pattern)` is a substring match: a blacklist entry `"AK"` blocks `AKM`, `AK74`, `AK101`, but also `Jacket`? No, but `"Mag"` blocks every magazine and `Magnum`, `"Rag"` blocks `Rags` and `Rag...` variants, `"Bag"` blocks `TaloonBag` and `BandageDressing`? (`bag` ⊂ `bandage` — yes). Use exact match or `IsKindOf` only, or require a `*` wildcard for substring.

### 3.7 Fresh-spawn kill on disconnect uses persisted playtime
[PlayerBase.c:298-321](../scripts/4_World/MapLink/entities/PlayerBase.c#L298)

`OnDisconnect` kills any player with `STAT_PLAYTIME <= 60`. Playtime is restored from the record via `m_Stats`, so an arriving transfer is safe only if stats loaded. If a modder's `UFDoManualServerTravel` or a partial record arrives with zero playtime, a legitimate character who disconnects within a minute of arrival is killed and (because `IsBeingTransferred()` is false by then) saved as dead. Consider a separate "spawned fresh this session" flag instead of the analytics stat.

### 3.8 `EEKilled` save condition
[PlayerBase.c:324-333](../scripts/4_World/MapLink/entities/PlayerBase.c#L324)

`( !IsBeingTransferred() && playtime > 60 ) || ( killer && killer != this )`: a transferring player killed by *another player* in the 350 ms window is saved as **dead** and then deleted → they arrive at the target as a fresh spawn with the fee paid. Protection is set 1 ms earlier via `SetAllowDamage(false)` so this needs a hit landing in the same frame, but zombies/bleeding already in flight can do it. Simplest: `if (IsBeingTransferred()) { mark delete; return super; }` before any save.

---

## 4. Low / hygiene

- [DeparturePointWidget.c:19-31](../scripts/4_World/MapLink/gui/DeparturePointWidget.c#L19): member declarations missing semicolons and two on one line (`ImageWidget m_TransferImage	TextWidget m_Transfer_label`). Compiles, but fragile.
- [Config.c `Valiate`](../scripts/3_Game/MapLink/Config.c): typo in the method name (public API surface).
- `mod.cpp` says version `1.0`, `config.cpp` CfgMods says `0.1`; `Build/@MapLink/meta.cpp` name is `MPBeta`.
- `Build/@MapLink/Addons/_MapLinkBase.pbo` is stale (git log says it was merged into `MapLink.pbo`). Both PBOs are dated 2025-11-25, older than the uncommitted work.
- `sampleconfig.json`: lowercase `"icon"` keys in several arrival refs (code field is `Icon`), departure "Gollenhausen Port" names `ServerName: "Chiemsee US1"` for a server listed as `Chiemsee US4`, all `Chance: 0` (treated as 0.01 by `GetChance`).
- `Schema/MapLink.json`: `additionalProperties: false` but missing `ServerID`, `ItemBlacklist`, `LogLevel_*`, `ConfigVersion`; says Name must equal ServerID (no longer true); Y "minimum 0" contradicts "Y ≤ 0 = ground"; `SafeZoneRadius/SafeZoneCoolDown` documented as "DOES NOTHING YET".
- `MapLink/data/StaticAssests/config.cpp`: five classes share `displayName = "GN_Hive_Boat"`, descriptions "Testing".
- `MapLinkNamalsk/` is an orphan addon (requires `namalsk_survival`, modded `WidgetLayoutName`, inventory layouts) that is not in the build and not referenced by `MapLink`.
- `.gitattributes` CRLF warnings on checkout; `TransferPoint.layout.bak` committed next to the live layout.
- `OnUFLoad` `Err`s for every stat missing from an older record; after any stat is added this spams once per login per player. Use `Debug`.
- `UF().Rest().GlobalsLoad/GlobalsSave/Log` are marked `@deprecated` in UF; the replacement is `UF().globals().Load/Save` with a proper callback (which also gives 1.1-1.3 their callbacks for free).
- `MissionBase.c:3` LSP: `UFrameworkReady` is `override` but the LSP cannot see UF's base; fine at runtime, noted so nobody "fixes" it.

---

## 5. Configured but unimplemented / dead code

| Item | Where | State |
|---|---|---|
| `SafeZoneRadius`, `SafeZoneCoolDown` | `ConfgClass.c:6-7` | Serialized, never read. Admins will set them and expect a safe zone. Either implement (block damage/actions within radius of the departure point) or delete from the class and schema. |
| `CanUseRuinedBills` | `ConfgClass.c:210-218` | Never passed to `UCurrency.SetCanUseRuined`; UF default accepts ruined bills, so `false` has no effect. One line in `Config.OnDataReceive` fixes it. |
| `MAPLINK_BLACKLISTDENIED` | `constants.c` | RPC id defined, never sent or handled; denial is done by notification instead. Delete. |
| `FallBackServer` | `ConfgClass.c` (`MapLinkArrivalPoint`) | Never read. |
| `MLReadPublicData` | `DayZGame.c:59-76` | Unused; uses `Print`/`Error2` directly, bypassing `MLLog`. |
| `ItemBase.MLAddQuantity/MLSetQuantity/MLHasQuantityBar` | `ItemBase.c` | Unused. |
| `m_ShouldChangeSize`, `m_ContentResize` | `DepaturePointMenu.c:22-23` | Unused (commented experiments). |
| `THive_ToggleDebug` (Home key) | `inputs/inputs.xml` | Input defined, no handler. Remove or wire to a debug overlay. |
| `OnExecuteServer` validation | `MapLinkOpenOnAny.c` | Only a TODO comment; server never validates the open-on-any target. Low risk since travel is validated separately. |
| `mapName` field | `ActionOpenMapLinkMenu.c:3` | Unused. |
| `ActionMapLinkOpenOnAny` excludes type `"Hive_Terminal"` by string | `MapLinkOpenOnAny.c:31` | Works, but any subclass of `Hive_Terminal` gets both actions. Use `Hive_Terminal.Cast`. |

---

## 6. Edge-case matrix (what happens today)

| Scenario | Today | Should be |
|---|---|---|
| API down at travel click | Fee charged, body deleted, target spawns fresh or stale | Refuse travel, refund, notify |
| API down at login | Fresh spawn after 30 s, record overwritten after 60 s of play | Kick with message, never save |
| API slow (>30 s) at login | Same as down | Same |
| Target server offline | Query fails open → travel allowed → client sits at connect screen → returns to origin, spawns at terminal, fee lost | Block row when status unknown, or refund on bounce |
| Arrival point not hosted by chosen server | Bounce back, fee lost | Server-side validation before charging |
| Player unconscious during restart, relogs elsewhere | Fresh spawn + duplicate | Redirect to `m_Server` |
| Player killed in the 350 ms travel window | Saved dead, deleted → fresh at target | Transfer wins; ignore death |
| Departure typo in `ArrivalPointName` | Client CTD | Validation + null guard |
| `Servers[].Map` blank | Client CTD in `GetNiceMapName` | Guard |
| Spawn point with `Radius >= 2` | Y = 0 | SurfaceY |
| Two terminals used in one session | Second never opens the menu | Clear global ref |
| Config saved by newer build, loaded by older | Log levels reset to defaults | Only reset when version is lower |
| Admin sets `RespawnServer` to a server that also has `RespawnServer` | Vanilla respawn on forbidden server | Follow the chain or validate |
| Blacklist `"Mag"` | Blocks `Magnum`, all mags | Exact or wildcard match |
| Travel from inside a vehicle / on a ladder / restrained | `UFDoTravel` has no state check; body kill while seated leaves vehicle seat state odd; restrained flag is saved but `SetupPlayer` does not re-apply it | Reject travel unless standing & unrestrained |
| Player has items in hands with attachments only partially saved | `SavePlayer` breaks at first non-attachment in LEVELORDER, so a non-attachment item appearing early stops the loop | Iterate full inventory via `UEntityStore` or skip instead of break |

---

## 7. UF integration notes (verified)

- `SteamQuery` callback signature and status mapping match MapLink (§3.5). `RequestCallCancel` only tracks in-flight cids; cancelling after completion is harmless.
- `UFCallbackBase` holds a weak ref to the target. `DeparturePointWidget`/`RespawnServerWidget` are `Managed` (via `ScriptedWidgetEventHandler`), so a destroyed widget is dropped safely; `MissionServer` (`LoadPlayerFromUDB` target) is not `Managed`, but it lives for the whole mission so that is fine.
- `UDBCallBack` turns `"{}"` into `UF_EMPTY`; `LoadPlayerFromUDB` only acts on `UF_SUCCESS`, so new players fall through correctly. Nothing distinguishes "new player" from "API error" downstream (§1.2).
- `UCurrency.Register` is called per config receive; UF re-registers idempotently. `SetCanUseRuined` never called (§5).
- `UF().Settings().Register` is server-gated inside UF, and MapLink also gates it; the ~100 KB HTML is read line-by-line with `FGets` each `UFrameworkReady`, which is once per mission. Fine.
- `UF().Rest().Log` from clients: UF only checks `ServerID != ""`; clients have `ServerID` via the client config RPC, so client logs do reach the API (§3.3).
- Deprecated `Rest().Globals*`: still functional, but the non-deprecated `UF().globals()` endpoint offers the callbacks the fixes in §1 need.

---

## 8. Production checklist

1. Make Save → redirect → kill a callback chain; refund on failure (§1.1, §1.3).
2. Treat "record unknown" at login as a hard stop, not a fresh spawn (§1.2).
3. `SurfaceY` in the random-radius path (§1.4).
4. Decide the unconscious policy and implement it server-side (§2.1).
5. Add config cross-reference validation (departure → arrival → spawn points → servers; map names non-empty) and null guards in the menu (§2.2, §2.3).
6. Server-side checks in `UFDoTravel`: server hosts the arrival point, player standing/unrestrained/not in vehicle, server-owned wait timer (§2.4, §2.5).
7. Stop shipping passwords and positions to clients (§2.6).
8. Clear the global menu ref; null-check the timer and the store cache (§3.1, §3.2).
9. Quiet the logs: API logging server-only and ERR-only by default, no `Err` from `ActionCondition`, version reset only on downgrade (§3.3).
10. Fix `ANYBLANK` server-side and the override-chain case (§3.4).
11. Blacklist exact/`IsKindOf` match (§3.6).
12. Remove dead config fields or implement them; delete unused code; rebuild both PBOs and drop `_MapLinkBase.pbo`; align versions; regenerate the schema (§4, §5).
13. Re-run the layout validator when the service is back; it was unavailable for this audit.
