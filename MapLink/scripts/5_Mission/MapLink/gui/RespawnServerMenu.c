// RespawnServerMenu - sub-widget overlay parented to InGameMenu's layoutRoot.
// Shown when the player clicks RESPAWN while dead, BEFORE the vanilla RespawnDialogue.
// Every server they're allowed to respawn on is a row - including the one they're already
// on. Picking that row is the old "RESPAWN HERE" (vanilla flow); any other row redirects
// via HiveSetReconnectTo + disconnect.
class RespawnServerMenu extends ScriptedWidgetEventHandler
{
	static string m_LayoutPath = "MapLink/gui/layouts/RespawnMenu.layout";

	protected Widget m_Root;
	protected Widget m_ServerGrid;
	protected TextWidget m_Heading;
	protected InGameMenu m_InGameMenu;

	protected ref array<ref RespawnServerWidget> m_ServerWidgets;
	protected ref array<ref RespawnServerEntry> m_ServerEntries;

	// entries is built (and owned) by the caller - see BuildEligibleServers
	void RespawnServerMenu(Widget parent, InGameMenu menu, array<ref RespawnServerEntry> entries)
	{
		m_InGameMenu = menu;
		m_ServerEntries = entries;

		m_Root = g_Game.GetWorkspace().CreateWidgets(m_LayoutPath, parent);
		if (!m_Root)
		{
			MLLog.Err("RespawnServerMenu: FAILED to create layout from " + m_LayoutPath);
			return;
		}

		m_ServerGrid = m_Root.FindAnyWidget("RespawnServers_Grid");
		m_Heading    = TextWidget.Cast(m_Root.FindAnyWidget("Heading"));
		if (!m_ServerGrid)
		{
			MLLog.Err("RespawnServerMenu: RespawnServers_Grid missing from " + m_LayoutPath);
			return;
		}

		if (m_Heading)
			m_Heading.SetText("SELECT RESPAWN SERVER");

		m_ServerWidgets = new array<ref RespawnServerWidget>;
		for (int i = 0; i < m_ServerEntries.Count(); i++)
		{
			RespawnServerEntry entry = m_ServerEntries.Get(i);
			if (!entry) continue;
			MLLog.Info("RespawnServerMenu:   [" + i.ToString() + "] " + entry.Name + " current=" + entry.IsCurrentServer.ToString());
			m_ServerWidgets.Insert(new RespawnServerWidget(m_ServerGrid, this, entry));
		}
		MLLog.Info("RespawnServerMenu: listed " + m_ServerWidgets.Count().ToString() + " servers");

		m_Root.Show(true);
	}

	void ~RespawnServerMenu()
	{
		MLLog.Info("RespawnServerMenu: Destructor");
		// Rows first: they hold widgets under m_Root and cancel their pending status queries
		m_ServerWidgets = NULL;
		if (m_Root)
			m_Root.Unlink();
	}

	// --- Static helpers ---

	// Fills the CALLER-OWNED array. It used to return a local `autoptr` container, which
	// Enforce destroys at scope exit - every caller got a freed array and the two that
	// stored it in an `autoptr` of their own destroyed it a second time. That double-free
	// is the respawn crash.
	static void BuildEligibleServers(array<ref RespawnServerEntry> entries)
	{
		if (!entries) return;
		entries.Clear();

		MapLinkConfig config = GetMapLinkConfig();
		if (!config || !config.Servers || config.Servers.Count() == 0) return;

		// Passwords never reach clients (the client config copy has them blanked); the redirect
		// is requested from the server, which holds them. Entries carry "" for the password.
		UServerData currentServerData = config.GetServer(UFConfig().ServerID, false);
		string respawnOverride = "";
		if (currentServerData)
			respawnOverride = currentServerData.RespawnServer;

		bool forcedOff = HasRespawnOverride();
		if (forcedOff && respawnOverride != "ANYBLANK")
		{
			// Specific RespawnServer (chained overrides resolved by the config): one choice
			UServerData respawnServer = config.GetRespawnTarget(currentServerData);
			if (respawnServer)
				entries.Insert(new RespawnServerEntry(respawnServer.Name, respawnServer.Map, respawnServer.IP, respawnServer.Port, "", respawnServer.QueryPort, false));
			return;
		}

		// ANYBLANK or no override: every server that takes respawns
		for (int i = 0; i < config.Servers.Count(); i++)
		{
			UServerData srv = config.Servers.Get(i);
			if (config.IsRespawnCandidate(currentServerData, srv))
				entries.Insert(new RespawnServerEntry(srv.Name, srv.Map, srv.IP, srv.Port, "", srv.QueryPort, false));
		}

		// The current server is a choice when nothing forces the player off it - picking it is
		// what "RESPAWN HERE" used to be
		if (!forcedOff && currentServerData)
			entries.Insert(new RespawnServerEntry(currentServerData.Name, currentServerData.Map, currentServerData.IP, currentServerData.Port, "", currentServerData.QueryPort, true));
	}

	static int CountOtherServers(array<ref RespawnServerEntry> entries)
	{
		int otherCount = 0;
		if (!entries) return 0;
		for (int i = 0; i < entries.Count(); i++)
		{
			if (entries.Get(i) && !entries.Get(i).IsCurrentServer)
				otherCount++;
		}
		return otherCount;
	}

	// Returns true if the current server has any RespawnServer override (specific or ANYBLANK)
	static bool HasRespawnOverride()
	{
		MapLinkConfig config = GetMapLinkConfig();
		if (!config || !config.Servers || config.Servers.Count() == 0) return false;

		string currentServerName = UFConfig().ServerID;
		UServerData currentServerData = config.GetServer(currentServerName, false);
		if (!currentServerData) return false;

		// Is() so a RespawnServer set to this server's own friendly Name (while the runtime
		// ID differs) is correctly treated as "no override" - raw compare caused every
		// respawn to force a full disconnect/reconnect against the same server
		return (currentServerData.RespawnServer != "" && !currentServerData.Is(currentServerData.RespawnServer));
	}

	// The one redirect path: ask the server, which validates the target against the config
	// and answers with MAPLINK_REDIRECTKICKED carrying the password it never gave the client
	static void RedirectTo(string name)
	{
		MLLog.Info("RespawnServerMenu: Requesting respawn redirect to " + name);
		g_Game.RPCSingleParam(NULL, MAPLINK_REQUESTRESPAWN, new Param1<string>(name), true, NULL);
	}

	// --- DayZ-style color helpers ---

	static void ColorHighlight(Widget w)
	{
		if (!w) return;
		Widget panel = w.FindAnyWidget(w.GetName() + "_panel");
		if (panel) panel.SetColor(ARGB(255, 0, 0, 0));
		TextWidget label = TextWidget.Cast(w.FindAnyWidget(w.GetName() + "_label"));
		if (label) label.SetColor(ARGB(255, 255, 0, 0));
	}

	static void ColorNormal(Widget w)
	{
		if (!w) return;
		Widget panel = w.FindAnyWidget(w.GetName() + "_panel");
		if (panel) panel.SetColor(ARGB(0, 0, 0, 0));
		TextWidget label = TextWidget.Cast(w.FindAnyWidget(w.GetName() + "_label"));
		if (label) label.SetColor(ARGB(255, 255, 255, 255));
	}

	static void ColorDisable(Widget w)
	{
		if (!w) return;
		Widget panel = w.FindAnyWidget(w.GetName() + "_panel");
		if (panel) panel.SetColor(ARGB(0, 0, 0, 0));
		TextWidget label = TextWidget.Cast(w.FindAnyWidget(w.GetName() + "_label"));
		if (label) label.SetColor(ARGB(120, 120, 120, 120));
	}

	// --- Server selection ---

	void OnServerSelected(RespawnServerEntry entry)
	{
		if (!entry || !m_InGameMenu) return;

		// Both paths defer: they destroy this overlay, and the click we're inside belongs to
		// a row widget this overlay owns - freeing it mid-event is a use-after-free.
		if (entry.IsCurrentServer)
		{
			MLLog.Info("RespawnServerMenu: Current server selected - vanilla respawn");
			GetGame().GetCallQueue(CALL_CATEGORY_GUI).Call(m_InGameMenu.MapLink_ContinueVanillaRespawn);
			return;
		}

		GetGame().GetCallQueue(CALL_CATEGORY_GUI).Call(m_InGameMenu.MapLink_RespawnOnServer, entry.Name);
	}
}
