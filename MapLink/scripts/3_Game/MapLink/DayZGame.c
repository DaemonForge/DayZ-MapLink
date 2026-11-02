modded class DayZGame {

	// --- Merged from _MapLinkBase ---
	autoptr UServerData ConnectTo;
	bool m_IsToTransfer = false;
	// --- End _MapLinkBase properties ---

	autoptr MapLinkCountTimerWidget m_MapLinkCountTimerWidget;

	// --- Merged from _MapLinkBase ---
	bool IsToTransfer(){
		return ( m_IsToTransfer && ConnectTo && ConnectTo.IP != "" );
	}

	string TransferToServerName(){
		if (ConnectTo){
			return ConnectTo.Name;
		}
		return "ERROR";
	}

	override void DeferredInit() {
		super.DeferredInit();
	}

	void HiveSetReconnectTo(UServerData data){
		ConnectTo = UServerData.Cast(data);
		if (ConnectTo){
			m_IsToTransfer = true;
		}
	}

	void HiveDoReconnect(UIScriptedMenu menu){
		if (ConnectTo && m_IsToTransfer){
			m_IsToTransfer = false;
			SetConnecting(true);
			DeleteTitleScreen();
			g_Game.Connect(menu, ConnectTo.IP, ConnectTo.Port, ConnectTo.Password);
			ConnectTo = NULL;
		}
	}
	// --- End _MapLinkBase methods ---

	void MapLinkStartCountDown(int time){
		if(!g_Game.IsClient()){return;}
		if (!m_MapLinkCountTimerWidget){
			m_MapLinkCountTimerWidget = new MapLinkCountTimerWidget;
		}
		m_MapLinkCountTimerWidget.Start(time);
	}

	void MapLinkStopCountDown(){
		if(!g_Game.IsClient()){return;}
		if (m_MapLinkCountTimerWidget){
			m_MapLinkCountTimerWidget.Stop();
		}
	}

	override void OnRPC(PlayerIdentity sender, Object target, int rpc_type, ParamsReadContext ctx){
		if (rpc_type == MAPLINK_REDIRECTKICKED && IsClient()){
			UServerData serverData = UServerData.ReadFromRPC(ctx);
			if (serverData){
				MLLog.Info("Kicked from Game");
				GetCallQueue(CALL_CATEGORY_SYSTEM).Call(DisconnectSessionForce);
				GetDayZGame().HiveSetReconnectTo(serverData);
				return;
			}
		}
		if (rpc_type == MAPLINK_NOTIFICATION && IsClient()){
			MLNotification.Receive(ctx);
			return;
		}
		//Dead player picked a respawn server: only the server knows the passwords, so it
		//validates the pick against the config and sends the redirect itself
		if (rpc_type == MAPLINK_REQUESTRESPAWN && IsServer() && sender){
			Param1<string> rrdata;
			Man requester = sender.GetPlayer();
			if (requester && requester.IsAlive()){
				MLLog.Err("Player " + sender.GetId() + " asked for a respawn redirect while alive - ignored");
			} else if (ctx.Read(rrdata)){
				MapLinkConfig cfg = GetMapLinkConfig();
				UServerData cur = cfg.GetServer(UFConfig().ServerID, false);
				UServerData respawnTarget = cfg.GetServer(rrdata.param1, false);
				if (respawnTarget && (cfg.IsRespawnCandidate(cur, respawnTarget) || respawnTarget == cfg.GetRespawnTarget(cur))){
					MLLog.Info("Respawn redirect " + sender.GetId() + " -> " + respawnTarget.Name);
					UServerData.SendRedirectRPC(respawnTarget, sender);
				} else {
					MLLog.Err("Player " + sender.GetId() + " asked to respawn on '" + rrdata.param1 + "' which is not an allowed respawn server");
				}
			}
			return;
		}
		super.OnRPC(sender, target, rpc_type, ctx);
	}
};
