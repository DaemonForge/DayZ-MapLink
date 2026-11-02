modded class MissionServer extends MissionBase
{
	string m_worldname;
	int MapLinkConfigRefreshTimer = 0;
	static int MAPLINK_CONFIG_REFRESH_TIME = 90000;

	override void OnMissionStart(){
		super.OnMissionStart();
		g_Game.GetWorldName(m_worldname);
		MLLog.Info("On Mission Start World: " + m_worldname + " Server: " + UFConfig().ServerID);
		m_MLPlayerStoreCache =  new MLPlayerStoreCache();
	}



	void LoadPlayerFromUDB(int cid, int status, string oid, string data){
      	if (status == UF_SUCCESS){  //If its a success
			PlayerDataStore dataload;
			if (UJSONHandler<PlayerDataStore>.FromString(data, dataload)){
				MLLog.Debug("LoadPlayerFromDB - Success ID:" + cid + " - GUID: " + oid );
				if (dataload.IsValid() && dataload.GUID == oid){
					MLLog.Info("Add Player to PlayerQue " + dataload.m_Name + "(" + dataload.GUID + ") Health:  " + dataload.m_Health + " PlayTime: " + dataload.m_TimeSurvivedValue + " Server: " + dataload.m_Server + " TransferPoint: " + dataload.m_TransferPoint);
					m_MLPlayerStoreCache.Add(oid, PlayerDataStore.Cast(dataload));
				} else {
					MLLog.Log("Player data invalid, treating as new player " + oid);
					m_MLPlayerStoreCache.SetState(oid, MLLoadState.EMPTY);
				}
				return;
			}
			MLLog.Err("LoadPlayerFromDB - Error Loading Data from the API - ID:" + cid + " - GUID: " + oid);
			m_MLPlayerStoreCache.SetState(oid, MLLoadState.FAILED);
			return;
      	}
		if (status == UF_EMPTY || status == UF_NOTFOUND){
			MLLog.Info("LoadPlayerFromDB - Empty Response - ID:" + cid + " - GUID: " + oid );
			m_MLPlayerStoreCache.SetState(oid, MLLoadState.EMPTY);
			return;
		}
        MLLog.Err("LoadPlayerFromDB - API CALL FAILED - CHECK OVER YOUR CONFIGS AND ENSURE THAT THE API IS RUNNING ID: " + oid + " S:" + status);
		m_MLPlayerStoreCache.SetState(oid, MLLoadState.FAILED);
	}

	override void OnClientPrepareEvent(PlayerIdentity identity, out bool useDB, out vector pos, out float yaw, out int preloadTimeout)
	{
		int CurrentTime = g_Game.GetTime();
		if (CurrentTime > MapLinkConfigRefreshTimer){
			MapLinkConfigRefreshTimer = CurrentTime + MAPLINK_CONFIG_REFRESH_TIME;
			GetMapLinkConfig().Load();
		}
		if (identity){
			// Drop any stale entry from a previous connect attempt that never spawned: if their
			// body was killed/looted since it was cached, spawning from it would duplicate gear
			m_MLPlayerStoreCache.Remove(identity.GetId());
			m_MLPlayerStoreCache.SetState(identity.GetId(), MLLoadState.PENDING);
			int cid = UF().db(PLAYER_DB).Load("MapLink", identity.GetId(), this, "LoadPlayerFromUDB");
			if (cid < 0){
				m_MLPlayerStoreCache.SetState(identity.GetId(), MLLoadState.FAILED);
			}
			MLLog.Info("Requesting Player Data from DataBase Call ID:" + cid + " - GUID: " + identity.GetId() );
			// Give the API load a wider window before the engine creates the character:
			// without this, a slow API response past the default preload timeout means the
			// player spawns fresh and their next save overwrites the real character record
			preloadTimeout = Math.Max(preloadTimeout, 30);
			//NotificationSystem.SimpleNoticiation(" Requesting you're login player Data From the API", "Notification","Notifications/gui/data/notifications.edds", -16843010, 10, identity);
		} else {
			MLLog.Info("Requesting Player Data from DataBase - GUID: NULL");
		}
		super.OnClientPrepareEvent(identity, useDB, pos, yaw, preloadTimeout);
	}

	override void OnEvent(EventType eventTypeId, Param params) {
		if (eventTypeId == ClientNewEventTypeID) {
			ClientNewEventParams newParams;
			Class.CastTo(newParams, params);
			//If the player was created, end if not spawn a new fresh spawn
			//Also need to spawn fresh spawns to be able to kick them with the redirect or they will get kick with a player not created message instead
			if (UFOnClientNewEvent(newParams.param1, newParams.param2, newParams.param3)){
				MLLog.Info("Player " + PlayerIdentity.Cast(newParams.param1).GetId() +" Was Created from API");
				return;
			}
			MLLog.Info("Player " + PlayerIdentity.Cast(newParams.param1).GetId() + " Spawning Fresh");

		}
		super.OnEvent(eventTypeId, params);
	}

	bool UFOnClientNewEvent(PlayerIdentity identity, vector pos, ParamsReadContext ctx)
	{
		PlayerDataStore playerdata;
		if (identity){
			int loadState = m_MLPlayerStoreCache.GetState(identity.GetId());
			if (loadState == MLLoadState.PENDING || loadState == MLLoadState.FAILED){
				//Spawning fresh here would make the next save overwrite the real record on the API.
				//Returning true without creating a player makes the engine kick with "player not
				//created" - the player can retry once the API answers.
				MLLog.Err("Player " + identity.GetId() + " API record not available (state " + loadState + ") - refusing to spawn fresh, kicking so they can retry");
				m_MLPlayerStoreCache.Remove(identity.GetId());
				return true;
			}
		}
		if (identity && m_MLPlayerStoreCache.Check(identity.GetId()) &&  m_MLPlayerStoreCache.Find(identity.GetId(), playerdata) && playerdata.IsValid()) {
			pos = "0 0 0";
			vector ori = "0 0 0";
			UServerData serverData;
			string transferPoint =  playerdata.m_TransferPoint;
			string FromServerName = playerdata.m_Server;

			//Unconscious is alive: they spawn from their record like anyone else
			if (!playerdata.IsAlive()){
				// Quiet lookup: the RespawnServer redirect is optional and single-server
				// setups legitimately have no Servers entry - don't Err on every respawn
				UServerData CurServerData = UServerData.Cast(GetMapLinkConfig().GetServer(UFConfig().ServerID, false));
				serverData = GetMapLinkConfig().GetRespawnTarget(CurServerData);
				if (serverData){
					MLNotification.Send(identity, "Map Link", "Redirecting to the correct server - " + serverData.Name, "set:maplink_icons image:redirect", 16);
					UServerData.SendRedirectRPC(serverData, identity);
				}
				MLLog.Info("Player " + identity.GetId() +" is dead on the API, spawning them fresh");
				MLLog.Debug("Removing Player from Queue " + identity.GetId());
				m_MLPlayerStoreCache.Remove(identity.GetId());
			    return false;
			}
			MLLog.Log("Spawning player " + identity.GetId() + " on: " + UFConfig().ServerID + " World: " + m_worldname + " at " + transferPoint);
			if (FromServerName != UFConfig().ServerID && transferPoint == "") {
				serverData = UServerData.Cast(GetMapLinkConfig().GetServer(playerdata.m_Server));
				if (!serverData){
					MLLog.Err("Cannot redirect player " + identity.GetId() + " to their server '" + FromServerName + "' - no Servers entry in the MapLink config; they will spawn fresh here");
					m_MLPlayerStoreCache.Remove(identity.GetId());
					return false;
				}
				MLNotification.Send(identity, "Map Link", "Redirecting to the correct server - " + FromServerName, "set:maplink_icons image:redirect", 16);
				UServerData.SendRedirectRPC(serverData, identity);
				MLLog.Info("Player " + identity.GetId() + " Redirected to correct server " +  FromServerName);
				MLLog.Debug("Removing Player from Queue " + identity.GetId());
				m_MLPlayerStoreCache.Remove(identity.GetId());
				return false;
			}
			if (FromServerName != UFConfig().ServerID && transferPoint != "") {
				MapLinkSpawnPointPos pointPos;
				if (!Class.CastTo(pointPos, GetMapLinkConfig().SpawnPointPos(transferPoint))){
					serverData = UServerData.Cast(GetMapLinkConfig().GetServer(FromServerName));
					if (!serverData){
						MLLog.Err("Cannot send player " + identity.GetId() + " back to '" + FromServerName + "' - no Servers entry in the MapLink config; they will spawn fresh here");
						m_MLPlayerStoreCache.Remove(identity.GetId());
						return false;
					}
					MLNotification.Send(identity, "Map Link", "Error On Connect - This server isn't set up correctly, sending you back to your original server - " + playerdata.m_Server, "set:maplink_icons image:redirect", 16);
					UServerData.SendRedirectRPC(serverData, identity);
					MLLog.Err("Server isn't set up to receive this arrival point(" + transferPoint + ") Player " + identity.GetId() + " Redirected back to previous server " +  playerdata.m_Server);

					MLLog.Debug("Removing Player from Queue " + identity.GetId());
					m_MLPlayerStoreCache.Remove(identity.GetId());
					return false;
				}
				pos = pointPos.Get();
				ori = pointPos.GetOrientation();
			}
			PlayerBase player = PlayerBase.Cast(PlayerDataStore.Cast(playerdata).CreateWithIdentity(PlayerIdentity.Cast(identity), pos));
			g_Game.SelectPlayer(identity, player);
			InvokeOnConnect(player, identity);
			SyncEvents.SendPlayerList();
			ControlPersonalLight(player);
			SyncGlobalLighting(player);
			PlayerDataStore.Cast(playerdata).SetupPlayer(player, pos, ori);
			if (FromServerName != UFConfig().ServerID && transferPoint != "") {
				int protectionTime = GetMapLinkConfig().GetProtectionTime(transferPoint);
				MLLog.Info("Adding Protection to " + playerdata.GUID + "  at " + transferPoint + " for " + protectionTime);
				if (protectionTime > 0){
					g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).Call(player.UpdateMapLinkProtection, protectionTime);
				}
			}
			g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(player.MLSaveArrival, 100);
			MLLog.Debug("Removing Player from Queue " + identity.GetId());
			m_MLPlayerStoreCache.Remove(identity.GetId());
			return true;
		}
		return false;
	}

	override void HandleBody(PlayerBase player)
	{
		if ( player && player.IsBeingTransferred() ){
			MLLog.Debug("HandleBody IsBeingTransferred Killing Player"); //Fail Safe
			player.SetAllowDamage(true);
			player.SetHealth("", "Health", 0);
			player.SetHealth("", "", 0);
		}
		super.HandleBody( player );
		if (player && ( player.MapLinkShouldDelete() || player.IsBeingTransferred() ) ) {
			MLLog.Debug("HandleBody IsBeingTransferred Removing body");
			// remove the body
			player.Delete();
		}
	}

#ifdef EXPANSIONMODCORE
	override void OnMissionFinish()
	{
		ExpansionGlobalID.s_IsMissionLoaded = false;

		super.OnMissionFinish();
	}
#endif
}