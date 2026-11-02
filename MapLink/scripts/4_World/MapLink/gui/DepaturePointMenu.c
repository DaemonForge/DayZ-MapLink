ref DeparturePointMenu m_DeparturePointMenu;


class DeparturePointMenu extends UIScriptedMenu
{
	static string 			m_LayoutPath = "MapLink/gui/layouts/TransferMenu.layout";

	protected MapLinkDepaturePoint m_MapLinkDepaturePoint;

	protected autoptr Timer CountDownTimer;
	protected int CountDownTimeRemaining;

	protected Widget m_ArrivalPoints;

	protected ButtonWidget m_Cancel;

	protected Widget m_TransferingTimeFrame;

	protected TextWidget m_TranferingCountDown;
	protected RichTextWidget m_Heading;

	protected autoptr array<autoptr DeparturePointWidget> dPointWidgets;

	protected string m_TravelTo_ArrivalPoint;
	protected string m_TravelTo_ServerName;

	override Widget Init()
    {
		CountDownTimer = new Timer();
		layoutRoot 				= Widget.Cast(g_Game.GetWorkspace().CreateWidgets(m_LayoutPath));

		m_ArrivalPoints 		= Widget.Cast(layoutRoot.FindAnyWidget("ArrivalPoints_Grid"));

		//Print(m_ContentResize);
		//m_ArrivalPoints.GetScript( m_ContentResize );
		//Print(m_ContentResize);
		m_Cancel 				= ButtonWidget.Cast(layoutRoot.FindAnyWidget("Cancel"));

		m_TransferingTimeFrame 	= Widget.Cast(layoutRoot.FindAnyWidget("TransferingTimeFrame"));

		m_TranferingCountDown 	= TextWidget.Cast(layoutRoot.FindAnyWidget("TranferingCountDown"));

		m_Heading				= RichTextWidget.Cast(layoutRoot.FindAnyWidget("Heading"));


		g_Game.GetCallQueue(CALL_CATEGORY_GUI).CallLater(this.CreateChildern, 50);
		return layoutRoot;
	}

	//Close-time work lives here, not in the destructor: the global m_DeparturePointMenu keeps
	//this object alive after CloseMenu, so the destructor only runs at the NEXT open
	override void OnHide(){
		super.OnHide();
		MLUnLockControls();
		if (CountDownTimer && CountDownTimer.IsRunning()){
			//Closed mid-countdown (ESC): the server timer is still running, tell it to stop
			SendCancel();
			CountDownTimer.Stop();
		}
	}

	void SetDeparturePoint(MapLinkDepaturePoint dPoint){
		m_MapLinkDepaturePoint = MapLinkDepaturePoint.Cast(dPoint);
		m_Heading.SetText(m_MapLinkDepaturePoint.DisplayName);
		MLLockControls();
	}


	void CreateChildern(){
		if (!dPointWidgets){
			 dPointWidgets = new array<autoptr DeparturePointWidget>;
		}
		// Compare in config-NAME space: spawn points reference servers by friendly Name,
		// while UFConfig().ServerID is the runtime ID - a raw ID compare never matched,
		// so the CURRENT server's own arrival points were listed as travel destinations
		string curName = GetMapLinkConfig().CurrentServerName();
		for (int i = 0; i < m_MapLinkDepaturePoint.ArrivalPoints.Count(); i++){
			MapLinkArrivalPoint arrivalPoint = MapLinkArrivalPoint.Cast(m_MapLinkDepaturePoint.ArrivalPoints.Get(i).Get());
			if (!arrivalPoint){
				MLLog.Err("Departure point '" + m_MapLinkDepaturePoint.DisplayName + "' references missing arrival point '" + m_MapLinkDepaturePoint.ArrivalPoints.Get(i).ArrivalPointName + "'");
				continue;
			}
			for (int j = 0; j < arrivalPoint.SpawnPoints.Count(); j++){
				if (arrivalPoint.SpawnPoints.Get(j).ServerName != curName){
					dPointWidgets.Insert(new DeparturePointWidget(m_ArrivalPoints, this, m_MapLinkDepaturePoint.ArrivalPoints.Get(i), arrivalPoint.SpawnPoints.Get(j)));
				}
			}
		}
	}


	//The server owns the wait: it is asked now and commits when its own timer runs out, so
	//the countdown here is only a display. Cancel tells the server to drop the pending travel.
	void InitTravel(string arrivalPoint, int CountDown, string serverName){
		m_TravelTo_ArrivalPoint = arrivalPoint;
		m_TravelTo_ServerName = serverName;
		PlayerBase player = PlayerBase.Cast(g_Game.GetPlayer());
		if (player){
			player.MLRequestTravel(arrivalPoint, serverName);
		}
		CountDownTimeRemaining = CountDown;
		CountDownTimer.Run(1, this, "StepCountDown", NULL, true);
		m_TranferingCountDown.SetText(CountDownTimeRemaining.ToString());
		m_TransferingTimeFrame.Show(true);
	}


	override bool OnClick( Widget w, int x, int y, int button )
	{
		if (w == m_Cancel){
			Cancel();
			return true;
		}
		return super.OnClick(w, x, y, button);
	}


	void StepCountDown(){
		m_TranferingCountDown.SetText(string.ToString(--CountDownTimeRemaining));
		if (CountDownTimeRemaining <= 0){
			CountDownTimer.Stop();
			DoTravel();
		}
	}

	void DoTravel(){
		g_Game.GetCallQueue(CALL_CATEGORY_GUI).CallLater(this.CloseSelf, 1);
	}

	protected void SendCancel(){
		PlayerBase player = PlayerBase.Cast(g_Game.GetPlayer());
		if (player){
			player.RPCSingleParam(MAPLINK_CANCELTRAVEL, new Param1<bool>(true), true, NULL);
		}
	}

	void CloseSelf(){
		g_Game.GetUIManager().CloseMenu(MAPLINK_DEPARTUREPOINTMENU);
	}

	void Cancel(){
		if (CountDownTimer.IsRunning()){
			SendCancel();
			CountDownTimer.Stop();
			m_TransferingTimeFrame.Show(false);
		} else {
			m_TravelTo_ArrivalPoint = "";
			m_TravelTo_ServerName = "";
			g_Game.GetUIManager().CloseMenu(MAPLINK_DEPARTUREPOINTMENU);
		}
	}

	protected void MLLockControls() {
        g_Game.GetMission().PlayerControlDisable(INPUT_EXCLUDE_INVENTORY);
        g_Game.GetUIManager().ShowUICursor(true);
    }

    protected void MLUnLockControls() {
        g_Game.GetMission().PlayerControlEnable(false);
        g_Game.GetInput().ResetGameFocus();
        g_Game.GetUIManager().ShowUICursor(false);
    }
}