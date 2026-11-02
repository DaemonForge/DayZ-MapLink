class RespawnServerWidget extends ScriptedWidgetEventHandler
{
	static string m_LayoutPath = "MapLink/gui/layouts/RespawnServerEntry.layout";

	RespawnServerMenu		m_Parent;
	RespawnServerEntry		m_Entry;
	int						m_LookupCid;
	bool					m_StatusAnswered = false;
	bool					m_ServerOnline = true;

	Widget					m_Root;
	Widget					m_HoverBG;

	ButtonWidget			m_SelectServer;
	TextWidget				m_SelectServer_Label;
	TextWidget				m_Name;
	TextWidget				m_Map_Text;

	Widget					m_Status_Frame;
	ImageWidget				m_Status_Image;
	TextWidget				m_Status_Text;
	Widget					m_PlayerCount_Frame;
	TextWidget				m_PlayerCount_Text;
	Widget					m_Queue_Frame;
	TextWidget				m_Queue_Text;

	void RespawnServerWidget(Widget parent, RespawnServerMenu menu, RespawnServerEntry entry)
	{
		m_Root			= g_Game.GetWorkspace().CreateWidgets(m_LayoutPath, Widget.Cast(parent), true);

		m_Parent		= RespawnServerMenu.Cast(menu);
		m_Entry			= entry;

		if (!m_Root || !m_Entry)
		{
			MLLog.Err("RespawnServerWidget: FAILED to create row from " + m_LayoutPath);
			return;
		}

		m_SelectServer	= ButtonWidget.Cast(m_Root.FindAnyWidget("SelectServer"));
		m_SelectServer_Label = TextWidget.Cast(m_Root.FindAnyWidget("SelectServer_label"));
		m_Name			= TextWidget.Cast(m_Root.FindAnyWidget("Server_Name"));
		m_Map_Text		= TextWidget.Cast(m_Root.FindAnyWidget("Map_Text"));
		m_HoverBG		= m_Root.FindAnyWidget("rootFrame_hover");

		m_Status_Frame		= Widget.Cast(m_Root.FindAnyWidget("Status_Frame"));
		m_Status_Image		= ImageWidget.Cast(m_Root.FindAnyWidget("Status_Image"));
		m_Status_Text		= TextWidget.Cast(m_Root.FindAnyWidget("Status_Text"));

		m_PlayerCount_Frame	= Widget.Cast(m_Root.FindAnyWidget("PlayerCount_Frame"));
		m_PlayerCount_Text	= TextWidget.Cast(m_Root.FindAnyWidget("PlayerCount_Text"));

		m_Queue_Frame		= Widget.Cast(m_Root.FindAnyWidget("Queue_Frame"));
		m_Queue_Text		= TextWidget.Cast(m_Root.FindAnyWidget("Queue_Text"));

		if (m_Name) m_Name.SetText(entry.Name);
		if (m_Map_Text) m_Map_Text.SetText(GetMapLinkConfig().GetNiceMapName(entry.MapName));
		// Spells out that picking your own server is the plain respawn - the standalone
		// "RESPAWN HERE" button that used to say this read as a separate, unrelated action
		if (m_SelectServer_Label)
		{
			if (entry.IsCurrentServer)
				m_SelectServer_Label.SetText("RESPAWN HERE");
			else
				m_SelectServer_Label.SetText("RESPAWN");
		}

		if (entry.QueryPort > 0 && entry.IP != "")
		{
			if (m_Status_Frame) m_Status_Frame.Show(true);
			m_LookupCid = UF().api().SteamQuery(entry.IP, entry.QueryPort.ToString(), this, "UpdateServerStatus");
			MLLog.Info("Respawn status: querying " + entry.IP + ":" + entry.QueryPort + " for '" + entry.Name + "' cid=" + m_LookupCid);
			// Watchdog: the ONLY way to tell "response never reached the callback" apart from
			// "the diagnostic log itself never shipped". Removed in the destructor so the queue
			// can't fire into a freed widget.
			g_Game.GetCallQueue(CALL_CATEGORY_GUI).CallLater(this.StatusWatchdog, 10000, false);
			// The current server is reachable by definition - never gate respawning where you
			// already are on a status query that may not answer
			m_ServerOnline = entry.IsCurrentServer;
		}
		else
		{
			MLLog.Err("Respawn UI: status hidden for '" + entry.Name + "' - IP='" + entry.IP + "' QueryPort=" + entry.QueryPort + " in the config this client loaded");
			if (m_Status_Frame) m_Status_Frame.Show(false);
		}

		m_Root.SetHandler(this);
		m_Root.Show(true);
	}

	void ~RespawnServerWidget()
	{
		//UF() is gone during a session teardown - the cancel is pointless then anyway
		if (UF())
			UF().RequestCallCancel(m_LookupCid);
		//A queued call into a freed widget is heap corruption
		if (g_Game)
			g_Game.GetCallQueue(CALL_CATEGORY_GUI).Remove(this.StatusWatchdog);
	}

	// Fires only if UpdateServerStatus never ran - the backend answers in ~70ms, so at 10s
	// a silent callback is the finding, not a slow server.
	void StatusWatchdog()
	{
		if (m_StatusAnswered) return;
		MLLog.Err("Respawn status WATCHDOG: no callback for cid=" + m_LookupCid + " after 10s - the response never reached UpdateServerStatus");
		if (m_Status_Image)
		{
			m_Status_Image.SetColor(ARGB(255, 255, 193, 7));
		}
		if (m_Status_Text)
		{
			m_Status_Text.SetText("Unknown");
			m_Status_Text.SetColor(ARGB(255, 255, 193, 7));
		}
		// Fail open, same as a failed query: a silent status backend left every row
		// permanently unclickable, i.e. a respawn menu you cannot respawn from
		m_ServerOnline = true;
	}

	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (w == m_SelectServer)
		{
			if (m_ServerOnline)
			{
				if (UF())
					UF().RequestCallCancel(m_LookupCid);
				m_Parent.OnServerSelected(m_Entry);
				return true;
			}
		}
		return super.OnClick(w, x, y, button);
	}

	// DayZ-style hover: white text → red on hover, subtle row highlight
	override bool OnMouseEnter(Widget w, int x, int y)
	{
		if (w == m_SelectServer && m_ServerOnline)
		{
			RespawnServerMenu.ColorHighlight(m_SelectServer);
			if (m_HoverBG) m_HoverBG.SetColor(ARGB(40, 200, 0, 0));
			return true;
		}
		return false;
	}

	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		if (w == m_SelectServer)
		{
			if (m_ServerOnline)
				RespawnServerMenu.ColorNormal(m_SelectServer);
			else
				RespawnServerMenu.ColorDisable(m_SelectServer);
			if (m_HoverBG) m_HoverBG.SetColor(ARGB(0, 0, 0, 0));
			return true;
		}
		return false;
	}

	void UpdateServerStatus(int cid, int status, string oid, UFServerStatus data)
	{
		m_StatusAnswered = true;
		string dataStatus = "<null>";
		if (data)
		{
			dataStatus = data.Status;
		}
		MLLog.Info("Respawn status callback cid=" + cid + " status=" + status + " data.Status=" + dataStatus);
		if (status == UF_SUCCESS && m_Root && m_Root.IsVisible() && m_Status_Image && data)
		{
			if (data.Status == "Online")
			{
				m_Status_Image.SetColor(ARGB(255, 105, 240, 174));
				if (m_Status_Text)
				{
					m_Status_Text.SetText("Online");
					m_Status_Text.SetColor(ARGB(255, 105, 240, 174));
				}
				m_ServerOnline = true;
				if (m_PlayerCount_Frame) m_PlayerCount_Frame.Show(true);
				if (m_PlayerCount_Text) m_PlayerCount_Text.SetText(data.Players.ToString() + "/" + data.MaxPlayers.ToString());
				if (data.QueuePlayers > 0)
				{
					if (m_Queue_Frame) m_Queue_Frame.Show(true);
					if (m_Queue_Text) m_Queue_Text.SetText(data.QueuePlayers.ToString());
				}
			}
			else
			{
				m_Status_Image.SetColor(ARGB(255, 255, 61, 0));
				if (m_Status_Text)
				{
					m_Status_Text.SetText("Offline");
					m_Status_Text.SetColor(ARGB(255, 255, 61, 0));
				}
				// You're standing on the current server - an "offline" reading for it is the
				// query being wrong, not a reason to block respawning where you are
				if (!m_Entry.IsCurrentServer)
				{
					m_ServerOnline = false;
					RespawnServerMenu.ColorDisable(m_SelectServer);
				}
			}
		}
		else
		{
			//Name the exact guard that failed instead of just the status code
			bool rootOk = false;
			if (m_Root)
			{
				rootOk = m_Root.IsVisible();
			}
			MLLog.Err("RespawnServerWidget - Error Returning Status: " + status + " (rootVisible=" + rootOk.ToString() + " statusImage=" + (m_Status_Image != null).ToString() + " data=" + (data != null).ToString() + ")");
			//Show a visible failure state instead of leaving the row blank forever
			if (m_Status_Image)
			{
				m_Status_Image.SetColor(ARGB(255, 255, 193, 7));
			}
			if (m_Status_Text)
			{
				m_Status_Text.SetText("Unknown");
				m_Status_Text.SetColor(ARGB(255, 255, 193, 7));
			}
			m_ServerOnline = true; // Default to online if query fails
		}
	}
}
