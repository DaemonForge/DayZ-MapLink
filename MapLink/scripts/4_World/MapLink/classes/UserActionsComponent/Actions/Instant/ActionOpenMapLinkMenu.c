class ActionMapLinkOpenOnTerminal extends ActionInteractBase
{
	void ActionMapLinkOpenOnTerminal(){
		m_CommandUID = DayZPlayerConstants.CMD_ACTIONMOD_ATTACHITEM;
	}

	override string GetText(){
		return "Open Departure Terminal";
	}


	override bool ActionCondition( PlayerBase player, ActionTarget target, ItemBase item ){
		if (GetMapLinkConfig().GetDepaturePoint(player.GetPosition())){
			return true;
		}
		return false;
	}


	override void OnExecuteClient( ActionData action_data ){
		super.OnExecuteClient( action_data );

		PlayerBase player = PlayerBase.Cast(action_data.m_Player);

		MapLinkDepaturePoint depaturePoint;
		if (player && Class.CastTo(depaturePoint, GetMapLinkConfig().GetDepaturePoint(player.GetPosition()))){
			player.MapLinkUpdateClientSettingsToServer();
			//See ActionMapLinkOpenOnAny: the global outlives the closed menu
			if (!m_DeparturePointMenu || !g_Game.GetUIManager().IsMenuOpen(MAPLINK_DEPARTUREPOINTMENU)){
				m_DeparturePointMenu = DeparturePointMenu.Cast(g_Game.GetUIManager().EnterScriptedMenu(MAPLINK_DEPARTUREPOINTMENU, NULL));
			}
			if (m_DeparturePointMenu){
				m_DeparturePointMenu.SetDeparturePoint(depaturePoint);
			}
		}
	}

};