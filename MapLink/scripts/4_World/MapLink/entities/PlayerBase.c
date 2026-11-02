modded class PlayerBase extends ManBase {

	protected autoptr Timer m_MapLink_UnderProtectionTimer;

	// --- Merged from _MapLinkBase ---
	override void Init()
	{
		super.Init();
		RegisterNetSyncVariableBool("m_MapLink_UnderProtection");
	}

	override void OnPlayerLoaded()
	{
		super.OnPlayerLoaded();
		if (GetIdentity()){
			m_MapLinkGUIDCache = GetIdentity().GetId();
			m_MapLinkNameCache = GetIdentity().GetName();
		}
	}



	protected void UpdateMapLinkProtectionClient(int time){
		MLLog.Debug("UpdateMapLinkProtectionClient" + time);
		if (time > 0){
			GetDayZGame().MapLinkStartCountDown(time);
			GetInputController().OverrideRaise(true, false);
			GetInputController().OverrideMeleeEvade(true, false);
		}
		if (time <= 0){
			GetDayZGame().MapLinkStopCountDown();
			GetInputController().OverrideMeleeEvade(false, false);
			GetInputController().OverrideRaise(false, false);
		}
	}


	void UpdateMapLinkProtection(int time = -1){
		MLLog.Debug("UpdateMapLinkProtection" + time);
		if (!g_Game.IsServer()){return;}
		RPCSingleParam(MAPLINK_UNDERPROTECTION, new Param1<int>(time), true, GetIdentity());
		if (m_MapLink_UnderProtection && time < 0){
			GetInputController().OverrideMeleeEvade(false, false);
			GetInputController().OverrideRaise(false, false);
			if (m_MapLink_UnderProtectionTimer){
				if (m_MapLink_UnderProtectionTimer.IsRunning()){
					m_MapLink_UnderProtectionTimer.Stop();
				}
			}
			RemoveProtectionSafe();
			return;
		}
		SetAllowDamage(false);
		m_MapLink_UnderProtection = true;
		GetInputController().OverrideMeleeEvade(true, false);
		GetInputController().OverrideRaise(true, false);

		SetSynchDirty();

		if (!m_MapLink_UnderProtectionTimer){
			m_MapLink_UnderProtectionTimer = new Timer;
		}
		if (m_MapLink_UnderProtectionTimer.IsRunning()){
			m_MapLink_UnderProtectionTimer.Stop();
		}
		m_MapLink_UnderProtectionTimer.Run(time, this, "UpdateMapLinkProtection", new Param1<int>(-1), false);
	}

	protected void RemoveProtectionSafe(){
		bool PlayerHasGodMode = false;
		#ifdef VPPADMINTOOLS
			if ( g_Game.IsServer() && hasGodmode ){
				MLLog.Log("RemoveProtectionSafe VPP ADMIN TOOLS ACTIVE");
				PlayerHasGodMode = true;
			}
		#endif
		#ifdef ZOMBERRY_AT
			if ( g_Game.IsServer() && ZBGodMode ){
				MLLog.Log("RemoveProtectionSafe ZOMBERRY ADMIN TOOLS ACTIVE");
				PlayerHasGodMode = true;
			}
		#endif
		#ifdef TRADER
			if (g_Game.IsServer() && m_Trader_IsInSafezone){
				MLLog.Log("RemoveProtectionSafe Player Is In Trader(DrJones) Safe Zone");
				PlayerHasGodMode = true;
			}
		#endif
		#ifdef TRADERPLUS
			if (g_Game.IsServer() && IsInsideSZ && IsInsideSZ.SZStatut){
				MLLog.Log("RemoveProtectionSafe Player Is In Trader+ Safe Zone");
				PlayerHasGodMode = true;
			}
		#endif
		if (!PlayerHasGodMode && g_Game.IsServer() ){
			SetAllowDamage(true);
		}
		m_MapLink_UnderProtection = false;
		SetSynchDirty();
	}


    override void OnStoreSave(ParamsWriteContext ctx)
    {
        super.OnStoreSave(ctx);
		//Making sure not to save freshspawns or dead people, dead people logic is handled in EEKilled
		if (!g_Game.IsClient() && GetHealth("","Health") > 0 && StatGet(AnalyticsManagerServer.STAT_PLAYTIME) >= MAPLINK_BODYCLEANUPTIME && !IsBeingTransferred() && !MapLinkShouldDelete()){
			StatUpdateByTime( AnalyticsManagerServer.STAT_PLAYTIME );
			this.SavePlayerToU();
			//Print("[UF] Would be saving player but not!");
		}
    }

	void SavePlayerToU(){
		MLSavePlayer("");
	}

	//callback = method on this player that receives the API answer, "" = fire and forget.
	//Returns the UF call id, -1 when nothing was sent (then no callback will ever come)
	protected int MLSavePlayer(string callback){
		int cid = -1;
		if (m_MapLinkGUIDCache && m_MapLinkNameCache && g_Game.IsServer()){
			MLLog.Debug("Saving Player to API " + m_MapLinkNameCache + "(" + m_MapLinkGUIDCache + ")" + " Health:  " + GetHealth("","Health") + " PlayTime: " +  StatGet(AnalyticsManagerServer.STAT_PLAYTIME) + " IsUnconscious: " + IsUnconscious() + " IsRestrained: " + IsRestrained() );
			autoptr PlayerDataStore teststore = new PlayerDataStore(PlayerBase.Cast(this));
			if (callback != ""){
				cid = UF().db(PLAYER_DB).Save("MapLink", m_MapLinkGUIDCache, teststore.ToJson(), this, callback);
			} else {
				cid = UF().db(PLAYER_DB).Save("MapLink", m_MapLinkGUIDCache, teststore.ToJson());
			}
			//Unconscious players are still locked to this server - only the dead release the lock
			if (IsAlive()){
				UF().db(PLAYER_DB).PublicSave("MapLink", m_MapLinkGUIDCache, SimpleValueStore.StoreValue(UFConfig().ServerID + "~" + m_TransferPoint),NULL,"");
			} else {
				UF().db(PLAYER_DB).PublicSave("MapLink", m_MapLinkGUIDCache, SimpleValueStore.StoreValue(""),NULL,"");
			}
			MLLog.Debug("Completed Saving Player to API " + m_MapLinkNameCache + "(" + m_MapLinkGUIDCache + ")");
			return cid;
		}
		MLLog.Debug("Failed to save player to API");
		return -1;
	}

	// --- Arrival save: the first save on a new server must land, or the API still says the
	// player is on the previous server and a quick logout loses everything since the transfer
	protected int m_MLArrivalSaveRetries = 0;

	void MLSaveArrival(){
		MLSavePlayer("OnArrivalSaveResult");
	}

	void OnArrivalSaveResult(int cid, int status, string oid, string data){
		if (status == UF_SUCCESS){
			m_MLArrivalSaveRetries = 0;
			return;
		}
		m_MLArrivalSaveRetries++;
		if (m_MLArrivalSaveRetries > 12){
			MLLog.Err("Arrival save for " + m_MapLinkGUIDCache + " failed " + m_MLArrivalSaveRetries + " times (status " + status + ") - giving up, the periodic save will keep trying");
			return;
		}
		MLLog.Err("Arrival save for " + m_MapLinkGUIDCache + " failed with status " + status + " - retrying in 5s");
		g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(this.MLSaveArrival, 5000, false);
	}


	void OnUFSave( PlayerDataStore data){
		int i = 0;
		for(i = 0; i < m_ModifiersManager.m_ModifierList.Count(); i++){
            ModifierBase mdfr = ModifierBase.Cast(m_ModifiersManager.m_ModifierList.GetElement(i));
            if (mdfr && mdfr.IsActive() && mdfr.IsPersistent()) {
				data.AddModifier( mdfr.GetModifierID(), mdfr.GetAttachedTime());
			}
		}
		for(i = 0; i < m_AgentPool.m_VirusPool.Count();i++){
			data.AddAgent(m_AgentPool.m_VirusPool.GetKey(i), m_AgentPool.m_VirusPool.GetElement(i));
		}
		data.m_TransferPoint = m_TransferPoint;
		data.m_BrokenLegState = m_BrokenLegState;
		MLCaptureStore(data);
		if (GetModifiersManager())
			SetPersistentFlag(PersistentFlag.AREA_PRESENCE, GetModifiersManager().IsModifierActive(eModifiers.MDF_AREAEXPOSURE));
		data.m_PersistentFlags = m_PersistentFlags;

		data.m_BleedingBits = GetBleedingBits();
		if (GetBleedingManagerServer()){
			GetBleedingManagerServer().OnUFSave(data);
		} else {
			MLLog.Log("Bleeding Manager is NULL");
		}
		if (m_PlayerStomach){
			for (i = 0; i < m_PlayerStomach.m_StomachContents.Count(); i++){
				StomachItem stomachItem;
				if (Class.CastTo(stomachItem, m_PlayerStomach.m_StomachContents.Get(i))){
					data.AddStomachItem(stomachItem.m_Amount, stomachItem.m_FoodStage, stomachItem.m_ClassName, stomachItem.m_Agents, stomachItem.GetTemperature());
				}
			}
		}
		if (GetPlayerStats()){
			for (i = 0; i < GetPlayerStats().GetPCO().m_PlayerStats.Count(); i++){
				PlayerStatBase TheStat = PlayerStatBase.Cast(GetPlayerStats().GetPCO().m_PlayerStats.Get(i));
				if (TheStat && TheStat.GetLabel() != ""){
					data.AddStat(TheStat.GetLabel(), TheStat.Get());
				}
			}
		}
		data.m_Camera3rdPerson = m_Camera3rdPerson;

		if (GetSymptomManager()){
			data.m_Symptoms = new TIntArray;
			array<ref SymptomBase> primaryQueue = GetSymptomManager().m_SymptomQueuePrimary;
			array<ref SymptomBase> secondaryQueue = GetSymptomManager().m_SymptomQueueSecondary;
			if (primaryQueue){
				for (int si = 0; si < primaryQueue.Count(); si++){
					if (primaryQueue.Get(si) && primaryQueue.Get(si).IsPersistent()){
						data.m_Symptoms.Insert(primaryQueue.Get(si).GetType());
					}
				}
			}
			if (secondaryQueue){
				for (int sj = 0; sj < secondaryQueue.Count(); sj++){
					if (secondaryQueue.Get(sj) && secondaryQueue.Get(sj).IsPersistent()){
						data.m_Symptoms.Insert(secondaryQueue.Get(sj).GetType());
					}
				}
			}
			if (data.m_Symptoms.Count() == 0){
				data.m_Symptoms = null;
			}
		}

		ArrowManagerPlayer arrowMgrSave = ArrowManagerPlayer.Cast(GetArrowManager());
		if (arrowMgrSave && arrowMgrSave.GetArrowsCount() > 0){
			data.m_ArrowsData = new array<autoptr UArrowData>;
			for (int ai = 0; ai < arrowMgrSave.GetArrowsCount(); ai++){
				EntityAI arrow = arrowMgrSave.GetArrow(ai);
				if (arrow){
					data.m_ArrowsData.Insert(new UArrowData(arrow.GetType(), arrow.GetLocalYawPitchRoll(), arrow.GetLocalPosition(), arrow.GetHierarchyPivot()));
				}
			}
			if (data.m_ArrowsData.Count() == 0){
				data.m_ArrowsData = null;
			}
		}
	}

	//Writes the vanilla store (and every mod loaded before MapLink) into the record. super here is
	//the next class down the mod chain, so MapLink should be last in -mod= to catch everything.
	//Mods loaded after MapLink are not captured.
	void MLCaptureStore(PlayerDataStore data){
		if (!MLStoreCapture.Ok()) return;
		ScriptReadWriteContext rw = new ScriptReadWriteContext;
		super.OnStoreSave(rw.GetWriteContext());
		data.m_StoreWords = MLStoreCapture.ToWords(rw);
		data.m_StoreVersion = g_Game.SaveVersion();
	}

	//True when the captured store was replayed; the hand-rolled fields are then already covered
	bool MLReplayStore(PlayerDataStore data){
		if (!data.m_StoreWords || data.m_StoreWords.Count() == 0 || !MLStoreCapture.Ok()) return false;
		ScriptReadWriteContext rw = MLStoreCapture.FromWords(data.m_StoreWords);
		if (!super.OnStoreLoad(rw.GetReadContext(), data.m_StoreVersion)){
			MLLog.Err("Store replay failed for " + MLPid() + " (version " + data.m_StoreVersion + ", " + data.m_StoreWords.Count() + " words) - falling back to hand-rolled fields");
			return false;
		}
		AfterStoreLoad();
		MLLog.Debug("Store replayed for " + MLPid() + " (" + data.m_StoreWords.Count() + " words)");
		return true;
	}

	void OnUFLoad( PlayerDataStore data){
		int i = 0;
		//Everything inside the !replayed blocks is what the vanilla store already holds; the
		//hand-rolled path stays as the fallback for records saved before capture existed
		bool replayed = MLReplayStore(data);

		if (!replayed){
			for (i = 0; i < GetPlayerStats().GetPCO().Get().Count(); i++){
				PlayerStatBase TheStat;
				float statvalue;
				if (Class.CastTo(TheStat, GetPlayerStats().GetPCO().Get().Get(i)) && data.ReadStat(TheStat.GetLabel(), statvalue)){
					TheStat.SetByFloatEx(statvalue);
				} else if (TheStat) {
					//Normal for stats added since the record was saved - not an error
					MLLog.Debug("No saved value for stat " + TheStat.GetLabel());
				}
			}

			if (data.m_Modifiers){
				for (i = 0; i < data.m_Modifiers.Count(); i++){
					if (data.m_Modifiers.Get(i)){
						ModifierBase mdfr = m_ModifiersManager.GetModifier(data.m_Modifiers.Get(i).ID());
						if (mdfr){
							if (mdfr.IsTrackAttachedTime() && data.m_Modifiers.Get(i).Value() >= 0){
								mdfr.SetAttachedTime(data.m_Modifiers.Get(i).Value());
							}
							m_ModifiersManager.ActivateModifier(data.m_Modifiers.Get(i).ID(), EActivationType.TRIGGER_EVENT_ON_CONNECT);
						} else {
							MLLog.Err("Modifier ID " + data.m_Modifiers.Get(i).ID() + " not found, skipping");
						}
					}
				}
			}
			if (data.m_Agents){
				for(i = 0; i < data.m_Agents.Count();i++){
					m_AgentPool.SetAgentCount(data.m_Agents.Get(i).ID(), data.m_Agents.Get(i).Value());
				}
			}
		}
		data.m_TransferPoint = "";
		m_TransferPoint = "";
		if (!replayed){
			m_BrokenLegState = data.m_BrokenLegState;
			m_PersistentFlags = data.m_PersistentFlags;
			//SetBleedingBits(data.m_BleedingBits);
			if (GetBleedingManagerServer()){
				GetBleedingManagerServer().OnUFLoad(data);
			} else {
				MLLog.Log("Bleeding Manager is NULL");
			}
			if (m_PlayerStomach && data.m_Stomach){
				for (i = 0; i < data.m_Stomach.Count(); i++){
					UStomachItem stomachItem;
					if (Class.CastTo(stomachItem, data.m_Stomach.Get(i))){
						m_PlayerStomach.AddToStomach(stomachItem.m_ClassName, stomachItem.m_Amount, stomachItem.m_FoodStage, stomachItem.m_Agents, stomachItem.m_Temperature);
					}
				}
			}
		}
		g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).Call(this.SetSynchDirty);
		g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(this.SendUFAfterLoadClient, 200);
		m_Camera3rdPerson = data.m_Camera3rdPerson && !g_Game.GetWorld().Is3rdPersonDisabled();

		if (replayed){
			return;
		}
		if (data.m_Symptoms && GetSymptomManager()){
			for (int si = 0; si < data.m_Symptoms.Count(); si++){
				int symptomId = data.m_Symptoms.Get(si);
				if (GetSymptomManager().IsSymptomPrimary(symptomId)){
					GetSymptomManager().QueueUpPrimarySymptom(symptomId);
				} else {
					GetSymptomManager().QueueUpSecondarySymptom(symptomId);
				}
			}
		}

		if (data.m_ArrowsData){
			for (int ai = 0; ai < data.m_ArrowsData.Count(); ai++){
				UArrowData arrowData = data.m_ArrowsData.Get(ai);
				if (arrowData && arrowData.m_Type != ""){
					int spawnFlags = ECE_KEEPHEIGHT | ECE_DYNAMIC_PERSISTENCY;
					EntityAI arrowEnt = EntityAI.Cast(g_Game.CreateObjectEx(arrowData.m_Type, arrowData.m_Pos, spawnFlags));
					if (arrowEnt){
						arrowEnt.SetQuantityToMinimum();
						arrowEnt.SetYawPitchRoll(arrowData.m_Angle);
						AddChild(arrowEnt, arrowData.m_Pivot);
					}
				}
			}
		}
	}

	void SendUFAfterLoadClient(){
		RPCSingleParam(MAPLINK_AFTERLOADCLIENT, new Param2<bool, bool>( true, m_Camera3rdPerson ), true, GetIdentity());
	}

	override void OnDisconnect(){
		MLCancelTravel();
		StatUpdateByTime( AnalyticsManagerServer.STAT_PLAYTIME );
		//If the player has played less than 1 minutes just kill them so their data doesn't save to the local database
		if ( StatGet(AnalyticsManagerServer.STAT_PLAYTIME) <= MAPLINK_BODYCLEANUPTIME){
			if (GetIdentity()){
				MLLog.Info("OnDisconnect Player: " + GetIdentity().GetName() + " (" + GetIdentity().GetId() +  ") they are fresh spawn PlayTime: " + StatGet(AnalyticsManagerServer.STAT_PLAYTIME));
			} else {
				MLLog.Info("OnDisconnect Player: NULL (NULL) they are fresh spawn PlayTime: " + StatGet(AnalyticsManagerServer.STAT_PLAYTIME));
			}
			SetAllowDamage(true);
			SetHealth("","", 0);
		}
		//If the player has played less than 1 minutes just kill them so their data doesn't save to the local database
		if ( IsBeingTransferred()){
			if (GetIdentity()){
				MLLog.Info("OnDisconnect Player: " + GetIdentity().GetName() + " (" + GetIdentity().GetId() +  ") Is Transfering");
			} else {
				MLLog.Info("OnDisconnect Player: NULL (NULL)  Is Transfering");
			}
			SetAllowDamage(true);
			SetHealth("","", 0);
		}
		super.OnDisconnect();
	}


	override void EEKilled( Object killer )
	{

		//Only save dead people who've been on the server for more than 1 minutes and who arn't tranfering.
		//A transferring player is never saved as dead: their record on the API is the live one
		//the next server spawns from, and the kill here is just the local-DB cleanup
		StatUpdateByTime( AnalyticsManagerServer.STAT_PLAYTIME );
		MLCancelTravel();
		if ( !IsBeingTransferred() && ( StatGet(AnalyticsManagerServer.STAT_PLAYTIME) > MAPLINK_BODYCLEANUPTIME || ( killer && killer != this ) ) ){
			this.SavePlayerToU();
			if (GetIdentity() && m_MLPlayerStoreCache){
				m_MLPlayerStoreCache.Remove(GetIdentity().GetId());
			}
		}
		//If they are transfering delete
		if ( IsBeingTransferred() ){
			if (GetIdentity()){
				MLLog.Info("Marking Player: " + GetIdentity().GetName() + " (" + GetIdentity().GetId() +  ") for delete cause of transfer" );
			} else {
				MLLog.Info("Marking Player: NULL (NULL)  for delete cause of transfer" );
			}
			//g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(this.Delete, 400, false);
			SetPosition(vector.Zero);
			m_MapLink_ShouldDelete = true;
		}

		//Fresh spawn just delete the body since I have to spawn players in to send notifications about player transfers
		if ( !IsBeingTransferred() && StatGet(AnalyticsManagerServer.STAT_PLAYTIME) <= MAPLINK_BODYCLEANUPTIME && ( !killer || killer == this )){
			if (GetIdentity()){
				MLLog.Info("Deleteing Player: " + GetIdentity().GetName() + " (" + GetIdentity().GetId() +  ") cause they are fresh spawn PlayTime: " + StatGet(AnalyticsManagerServer.STAT_PLAYTIME));
			} else {
				MLLog.Info("Deleteing Player: NULL (NULL) cause they are fresh spawn PlayTime: " + StatGet(AnalyticsManagerServer.STAT_PLAYTIME));
			}
			g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(this.Delete, 400, false);
			SetPosition(vector.Zero);
			m_MapLink_ShouldDelete = true;
		}
		super.EEKilled( killer );
	}


	override void OnUnconsciousStart()
	{
		super.OnUnconsciousStart();
		StatUpdateByTime( AnalyticsManagerServer.STAT_PLAYTIME );
		SavePlayerToU();
	}

	override void OnUnconsciousStop(int pCurrentCommandID)
	{
		super.OnUnconsciousStop(pCurrentCommandID);
		StatUpdateByTime( AnalyticsManagerServer.STAT_PLAYTIME );
		SavePlayerToU();
	}

	void MapLinkUpdateClientSettingsToServer(){
		if (g_Game.IsClient()){
			RPCSingleParam(MAPLINK_UPDATE3RDPERSON, new Param1<bool>(m_Camera3rdPerson), true, NULL);
		}
	}

	void UFKillAndDeletePlayer(){
		if (GetIdentity()){
			MLLog.Info("Killing for transfering Player: " + GetIdentity().GetName() + " (" + GetIdentity().GetId() +  ")" );
		} else{
			MLLog.Info("Killing for transfering Player: NULL (NULL)" );
		}
		SetAllowDamage(true);
		SetHealth("","", 0);
	}

	// --- Travel ---
	// The client only asks. The server runs the transition wait, re-checks, charges, saves
	// with a confirmed API answer and only THEN redirects; a failed save refunds and leaves
	// the player where they stand instead of killing them into a dead local record.
	protected string m_MLPendingArrival = "";
	protected string m_MLPendingServer = "";
	protected int m_MLPendingCost = 0;
	protected int m_MLPendingCurrency = 0;
	protected bool m_MLTravelCommitted = false;

	protected string MLPid(){
		if (GetIdentity()){
			return GetIdentity().GetName() + " (" + GetIdentity().GetId() + ")";
		}
		return "NULL (NULL)";
	}

	void MLRequestTravel(string arrivalPoint, string serverName ){
		if (g_Game.IsClient()){
			MLLog.Debug("Requesting to travel to " + arrivalPoint + " on Server: " + serverName);
			RPCSingleParam(MAPLINK_REQUESTTRAVEL, new Param2<string, string>(arrivalPoint,  serverName), true, NULL);
		}
		if (g_Game.IsServer()){
			MLLog.Debug("Player: " + MLPid() + " is requesting to travel to " + arrivalPoint + " on Server: " + serverName);
			UFDoTravel(arrivalPoint, serverName);
		}
	}

	//Client asked to cancel, or the player left/died before the wait ran out. No-op once committed.
	void MLCancelTravel(){
		if (!g_Game.IsServer() || m_MLTravelCommitted){
			return;
		}
		if (m_MLPendingArrival != ""){
			MLLog.Info("Player: " + MLPid() + " travel to " + m_MLPendingArrival + " cancelled");
		}
		m_MLPendingArrival = "";
		m_MLPendingServer = "";
		g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(this.UFCommitTravel);
	}

	protected void MLNotify(string title, string text){
		if (GetIdentity()){
			MLNotification.Send(GetIdentity(), title, text, "set:maplink_icons image:status");
		}
	}

	//State checks shared by the request, the commit and manual travel. reason is player facing.
	protected bool MLCanTravelNow(UServerData serverData, int cost, int id, out string reason){
		if (!GetIdentity() || !IsAlive() || IsUnconscious() || IsRestrained() || GetCommand_Vehicle()){
			reason = "You cannot travel right now.";
			return false;
		}
		string blacklistedItem = serverData.FindFirstBlacklistedItem(PlayerBase.Cast(this));
		if (blacklistedItem != ""){
			MLLog.Info("Player " + MLPid() + " denied transfer to " + serverData.Name + " - blacklisted item: " + blacklistedItem);
			reason = "You cannot transfer to " + serverData.Name + " because '" + serverData.GetItemDisplayName(blacklistedItem) + "' is not allowed on that server.";
			return false;
		}
		if (cost > 0 && UGetPlayerBalance(GetMapLinkConfig().GetCurrencyKey(id)) < cost){
			reason = "You do not have enough " + GetMapLinkConfig().GetCurrencyKey(id) + ".";
			return false;
		}
		return true;
	}

	bool UFDoManualServerTravel(string arrivalPoint, UServerData serverData, int cost = 0, int id = 0){
		if (!serverData){
			MLLog.Err("Manual Travel of user " + MLPid() + " to " + arrivalPoint + " failed NULL Server Data");
			return false;
		}
		string reason = "You already have a transfer pending.";
		if (m_MLPendingArrival != "" || !MLCanTravelNow(serverData, cost, id, reason)){
			MLLog.Err("Manual Travel of user " + MLPid() + " to " + arrivalPoint + " on " + serverData.Name + " failed: " + reason);
			MLNotify("MapLink - Transfer Blocked", reason);
			return false;
		}
		MLStartTransfer(serverData, arrivalPoint, cost, id);
		return true;
	}

	protected bool UFDoTravel(string arrivalPoint, string serverName){
		if (m_MLPendingArrival != ""){
			MLLog.Info("Player " + MLPid() + " already has a travel pending to " + m_MLPendingArrival);
			return false;
		}
		UServerData serverData = UServerData.Cast( GetMapLinkConfig().GetServer( serverName ) );
		MapLinkDepaturePoint dpoint = MapLinkDepaturePoint.Cast( GetMapLinkConfig().GetDepaturePoint( GetPosition() ) );
		MapLinkArrivalPoint arrival = GetMapLinkConfig().GetArrivalPoint(arrivalPoint);
		int cost;
		int id;
		int waitTime;
		//The arrival point must be offered by this departure point AND exist on the target server,
		//otherwise the player lands on a server that bounces them straight back
		if (!dpoint || !serverData || !arrival || !dpoint.GetArrivalPointData(arrivalPoint, id, cost, waitTime) || !arrival.HasServer(serverData)){
			MLLog.Err("User " + MLPid() + " Tried to travel to " + arrivalPoint + " on " + serverName + " but validation failed");
			MLNotify("MapLink - Transfer Blocked", "That destination is not available from here.");
			return false;
		}
		string reason;
		if (!MLCanTravelNow(serverData, cost, id, reason)){
			MLNotify("MapLink - Transfer Blocked", reason);
			return false;
		}
		m_MLPendingArrival = arrivalPoint;
		m_MLPendingServer = serverData.Name;
		MLLog.Info("Player: " + MLPid() + " travel to " + arrivalPoint + " on " + serverData.Name + " starts in " + waitTime + "s");
		g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(this.UFCommitTravel, Math.Max(waitTime, 0) * 1000, false);
		return true;
	}

	//Transition wait is over: re-check everything, then charge and save
	void UFCommitTravel(){
		string arrivalPoint = m_MLPendingArrival;
		if (arrivalPoint == "" || m_MLTravelCommitted){
			return;
		}
		UServerData serverData = UServerData.Cast( GetMapLinkConfig().GetServer( m_MLPendingServer ) );
		MapLinkDepaturePoint dpoint = MapLinkDepaturePoint.Cast( GetMapLinkConfig().GetDepaturePoint( GetPosition() ) );
		int cost;
		int id;
		int waitTime;
		string reason = "You moved away from the terminal.";
		if (!serverData || !dpoint || !dpoint.GetArrivalPointData(arrivalPoint, id, cost, waitTime) || !MLCanTravelNow(serverData, cost, id, reason)){
			MLCancelTravel();
			MLNotify("MapLink - Transfer Cancelled", reason);
			return;
		}
		MLStartTransfer(serverData, arrivalPoint, cost, id);
	}

	protected void MLStartTransfer(UServerData serverData, string arrivalPoint, int cost, int id){
		m_MLTravelCommitted = true;
		m_MLPendingArrival = arrivalPoint;
		m_MLPendingServer = serverData.Name;
		m_MLPendingCost = cost;
		m_MLPendingCurrency = id;
		if (cost > 0){
			URemoveMoney(GetMapLinkConfig().GetCurrencyKey(id), cost);
		}
		this.UFSaveTransferPoint(arrivalPoint);
		SetAllowDamage(false);
		MLLog.Info("Player: " + MLPid() + " saving for transfer to " + serverData.Name + " at ArrivalPoint: " + arrivalPoint);
		if (MLSavePlayer("OnTravelSaveResult") < 0){
			//Nothing was sent, so no callback will ever come: fail now instead of leaving the
			//player invulnerable, fare gone and flagged as transferring until they relog
			OnTravelSaveResult(-1, UF_ERROR, m_MapLinkGUIDCache, "");
		}
	}

	void OnTravelSaveResult(int cid, int status, string oid, string data){
		UServerData serverData = UServerData.Cast( GetMapLinkConfig().GetServer( m_MLPendingServer ) );
		if (status == UF_SUCCESS && serverData && GetIdentity()){
			MLLog.Info("Player: " + MLPid() + " Sending to Server: " + serverData.Name + "(" + serverData.IP  + ":" + serverData.Port.ToString() + ") at ArrivalPoint: " + m_MLPendingArrival );
			UServerData.SendRedirectRPC(serverData, GetIdentity());
			g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(this.UFKillAndDeletePlayer, 350, false);
			return;
		}
		//Save not confirmed: the API may still hold the pre-transfer record, so the player stays
		//here with their gear. The next periodic save clears the transfer flag on the API too.
		MLLog.Err("Player: " + MLPid() + " transfer save to API failed with status " + status + " - transfer aborted, player kept here");
		if (!IsAlive()){
			//Already a corpse (killed on disconnect or during the save window): saving now would
			//overwrite the alive record the API still holds with a dead one
			return;
		}
		this.UFSaveTransferPoint("");
		if (m_MLPendingCost > 0){
			UAddMoney(GetMapLinkConfig().GetCurrencyKey(m_MLPendingCurrency), m_MLPendingCost);
		}
		if (!IsUnderMapLinkProtection()){
			SetAllowDamage(true);
		}
		m_MLTravelCommitted = false;
		m_MLPendingArrival = "";
		m_MLPendingServer = "";
		m_MLPendingCost = 0;
		MLNotify("MapLink - Transfer Failed", "Your character could not be saved to the API. The transfer was cancelled and your fare refunded.");
		SavePlayerToU();
	}

	override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
	{
		super.OnRPC(sender, rpc_type, ctx);

		if (rpc_type == MAPLINK_AFTERLOADCLIENT && g_Game.IsClient()) {
			Param2<bool, bool> alcdata;
			if (ctx.Read(alcdata))	{
				if (alcdata.param1){
					UFAfterLoadClient();
					m_Camera3rdPerson = alcdata.param2 && !g_Game.GetWorld().Is3rdPersonDisabled();
				}
			}
		}
		if (rpc_type == MAPLINK_UNDERPROTECTION && g_Game.IsClient()) {
			Param1<int> updata;
			if (ctx.Read(updata))	{
				UpdateMapLinkProtectionClient(updata.param1);
			}
		}

		if ( rpc_type == MAPLINK_REQUESTTRAVEL && sender && GetIdentity() && g_Game.IsServer() ){
			Param2<string, string> rtdata;
			if (ctx.Read(rtdata) && GetIdentity().GetId() == sender.GetId())	{
				UFDoTravel(rtdata.param1, rtdata.param2);
			}
		}

		if ( rpc_type == MAPLINK_CANCELTRAVEL && sender && GetIdentity() && g_Game.IsServer() && GetIdentity().GetId() == sender.GetId() ){
			MLCancelTravel();
		}

		if ( rpc_type == MAPLINK_UPDATE3RDPERSON && sender && GetIdentity() && g_Game.IsServer() ) {
			Param1<bool> trdpdata;
			if ( ctx.Read(trdpdata) && GetIdentity().GetId() == sender.GetId()) {
				m_Camera3rdPerson = trdpdata.param1;
			}
		}

	}

	void UFAfterLoadClient(){
		this.UpdateInventoryMenu();
	}



	override void SetSuicide(bool state)
	{
		super.SetSuicide(state);

		if (state && IsUnderMapLinkProtection() && g_Game.IsServer()){
			SetAllowDamage(true);
		}
	}


	override void SetActions(out TInputActionMap InputActionMap) {

		super.SetActions(InputActionMap);
		AddAction(ActionMapLinkOpenOnAny, InputActionMap);

	}

	bool FindDepaturePointForEntity(EntityAI entity, out MapLinkDepaturePoint depaturePoint){
		if (!entity)
			return false;

		if (!depaturePoint){ //So you can use super here and if the point is set don't set it.
			if (GetMapLinkConfig().IsDepaturePoint(entity.GetType(), entity.GetPosition())){
				depaturePoint = MapLinkDepaturePoint.Cast(GetMapLinkConfig().GetDepaturePointAny(entity.GetType(), entity.GetPosition()));
				return true;
			}
			return false;
		}
		return true;
	}

}


modded class DayZPlayerMeleeFightLogic_LightHeavy
{
    override bool HandleFightLogic(int pCurrentCommandID, HumanInputController pInputs, EntityAI pEntityInHands, HumanMovementState pMovementState, out bool pContinueAttack)
	{
        PlayerBase player = PlayerBase.Cast(m_DZPlayer);

        if (player)
        {
            if (player.IsUnderMapLinkProtection())
            return false;
        }

        return super.HandleFightLogic(pCurrentCommandID, pInputs, pEntityInHands, pMovementState, pContinueAttack);
    }
}

modded class ActionUnpin extends ActionSingleUseBase
{
    override bool ActionCondition( PlayerBase player, ActionTarget target, ItemBase item )
	{
        if (player.IsUnderMapLinkProtection())
            	return false;

		return super.ActionCondition(player, target, item);
	}
}