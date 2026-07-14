// RespawnServerMenu - sub-widget overlay parented to InGameMenu's layoutRoot.
// Shown when player clicks RESPAWN while dead, BEFORE the vanilla RespawnDialogue.
// Selecting "RESPAWN HERE" proceeds with vanilla flow (character picker etc).
// Selecting another server redirects via HiveSetReconnectTo + disconnect.
class RespawnServerMenu extends ScriptedWidgetEventHandler
{
	static string m_LayoutPath = "MapLink/gui/layouts/RespawnMenu.layout";
	
	protected Widget m_Root;
	protected Widget m_ServerGrid;
	protected ButtonWidget m_VanillaRespawn;
	protected TextWidget m_Heading;
	protected InGameMenu m_InGameMenu;
	
	protected ref array<ref RespawnServerWidget> m_ServerWidgets;
	protected ref array<ref RespawnServerEntry> m_ServerEntries;
	
	void RespawnServerMenu(Widget parent, InGameMenu menu)
	{
		m_InGameMenu = menu;
		MLLog.Info("RespawnServerMenu: Constructor - parent=" + parent.GetName() + " parentVisible=" + parent.IsVisible().ToString());
		
		m_Root = g_Game.GetWorkspace().CreateWidgets(m_LayoutPath, parent);
		if (!m_Root)
		{
			MLLog.Err("RespawnServerMenu: FAILED to create layout from " + m_LayoutPath);
			return;
		}
		
		MLLog.Info("RespawnServerMenu: Layout created - root=" + m_Root.GetName());
		
		m_ServerGrid     = m_Root.FindAnyWidget("RespawnServers_Grid");
		m_VanillaRespawn = ButtonWidget.Cast(m_Root.FindAnyWidget("VanillaRespawn"));
		m_Heading        = TextWidget.Cast(m_Root.FindAnyWidget("Heading"));
		
		MLLog.Info("RespawnServerMenu: Grid=" + (m_ServerGrid != null).ToString() + " Btn=" + (m_VanillaRespawn != null).ToString() + " Heading=" + (m_Heading != null).ToString());
		
		m_Root.SetHandler(this);
		
		if (m_Heading)
			m_Heading.SetText("SELECT SERVER");
		
		// Hide "RESPAWN HERE" if current server has a respawn override (can't stay here)
		if (m_VanillaRespawn && HasRespawnOverride())
		{
			m_VanillaRespawn.Show(false);
			MLLog.Info("RespawnServerMenu: Hiding RESPAWN HERE - server has respawn override");
		}
		
		PopulateServers();
		
		m_Root.Show(true);
		MLLog.Info("RespawnServerMenu: Visible=" + m_Root.IsVisible().ToString());
	}
	
	void ~RespawnServerMenu()
	{
		MLLog.Info("RespawnServerMenu: Destructor");
		if (m_Root)
			m_Root.Unlink();
	}
	
	protected void PopulateServers()
	{
		m_ServerEntries = BuildEligibleServers();
		m_ServerWidgets = new array<ref RespawnServerWidget>;
		
		MLLog.Info("RespawnServerMenu: " + m_ServerEntries.Count().ToString() + " eligible servers");
		
		int created = 0;
		for (int i = 0; i < m_ServerEntries.Count(); i++)
		{
			RespawnServerEntry entry = m_ServerEntries.Get(i);
			MLLog.Info("RespawnServerMenu:   [" + i.ToString() + "] " + entry.Name + " current=" + entry.IsCurrentServer.ToString());
			
			if (entry.IsCurrentServer)
				continue;
			
			m_ServerWidgets.Insert(new RespawnServerWidget(m_ServerGrid, this, entry));
			created++;
		}
		MLLog.Info("RespawnServerMenu: Created " + created.ToString() + " server widgets");
	}
	
	// --- Static helpers ---

	static array<ref RespawnServerEntry> BuildEligibleServers()
	{
		autoptr array<ref RespawnServerEntry> entries = new array<ref RespawnServerEntry>;
		MapLinkConfig config = GetMapLinkConfig();
		if (!config || !config.Servers || config.Servers.Count() == 0) return entries;
		
		string currentServerName = UFConfig().ServerID;
		UServerData currentServerData = config.GetServer(currentServerName, false);
		
		string respawnOverride = "";
		if (currentServerData)
			respawnOverride = currentServerData.RespawnServer;
		
		bool overrideIsSelf = (respawnOverride == currentServerName || (currentServerData && currentServerData.Is(respawnOverride)));
		bool hasSpecificOverride = (respawnOverride != "" && !overrideIsSelf && respawnOverride != "ANYBLANK");
		bool hasAnyBlank = (respawnOverride == "ANYBLANK");
		
		if (hasSpecificOverride)
		{
			// Specific RespawnServer: only that one server is eligible (must have an IP -
			// a blank-IP target would auto-redirect players to an empty address)
			UServerData respawnServer = config.GetServer(respawnOverride, false);
			if (respawnServer && respawnServer.IP != "")
			{
				if (respawnServer.RespawnServer == "" || respawnServer.Is(respawnServer.RespawnServer))
					entries.Insert(new RespawnServerEntry(respawnServer.Name, respawnServer.Map, respawnServer.IP, respawnServer.Port, respawnServer.Password, respawnServer.QueryPort, false));
				else
					MLLog.Info("RespawnServerMenu: Override target '" + respawnServer.Name + "' has its own RespawnServer set, skipping");
			}
		}
		else if (hasAnyBlank)
		{
			// ANYBLANK: only servers that have no RespawnServer set (blank) are eligible, exclude current server
			for (int i = 0; i < config.Servers.Count(); i++)
			{
				UServerData srv = config.Servers.Get(i);
				if (!srv || srv.IP == "") continue;
				
				if (srv.Is(currentServerName))
					continue; // Can't respawn here - ANYBLANK forces a different server
				
				// Only include servers with blank RespawnServer (or self-referencing)
				if (srv.RespawnServer != "" && !srv.Is(srv.RespawnServer))
					continue;

				entries.Insert(new RespawnServerEntry(srv.Name, srv.Map, srv.IP, srv.Port, srv.Password, srv.QueryPort, false));
			}
		}
		else
		{
			// No override: all servers without their own RespawnServer are eligible
			for (int k = 0; k < config.Servers.Count(); k++)
			{
				UServerData srv2 = config.Servers.Get(k);
				if (!srv2 || srv2.IP == "") continue;
				
				bool isCurrent2 = srv2.Is(currentServerName);
				
				if (!isCurrent2 && srv2.RespawnServer != "" && !srv2.Is(srv2.RespawnServer))
					continue;
				
				entries.Insert(new RespawnServerEntry(srv2.Name, srv2.Map, srv2.IP, srv2.Port, srv2.Password, srv2.QueryPort, isCurrent2));
			}
		}
		
		// Only add current server when there's no forced respawn override
		if (!hasSpecificOverride && !hasAnyBlank)
		{
			bool hasCurrentServer = false;
			for (int j = 0; j < entries.Count(); j++)
			{
				if (entries.Get(j).IsCurrentServer)
				{
					hasCurrentServer = true;
					break;
				}
			}
			if (!hasCurrentServer && currentServerData)
				entries.Insert(new RespawnServerEntry(currentServerData.Name, currentServerData.Map, currentServerData.IP, currentServerData.Port, currentServerData.Password, currentServerData.QueryPort, true));
		}
		
		return entries;
	}
	
	static bool HasOtherServers()
	{
		autoptr array<ref RespawnServerEntry> entries = BuildEligibleServers();
		int otherCount = 0;
		for (int i = 0; i < entries.Count(); i++)
		{
			if (!entries.Get(i).IsCurrentServer)
				otherCount++;
		}
		return otherCount > 0;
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
	
	// Returns the direct RespawnServer entry if current server has a specific (non-ANYBLANK) override
	static RespawnServerEntry GetDirectRespawnServer()
	{
		MapLinkConfig config = GetMapLinkConfig();
		if (!config || !config.Servers || config.Servers.Count() == 0) return NULL;
		
		string currentServerName = UFConfig().ServerID;
		UServerData currentServerData = config.GetServer(currentServerName, false);
		if (!currentServerData) return NULL;
		
		string respawnOverride = currentServerData.RespawnServer;
		// Is() self-check: an override naming this server's own friendly Name is not a
		// redirect (raw ServerID compare caused an infinite self-reconnect loop on respawn)
		if (respawnOverride == "" || currentServerData.Is(respawnOverride) || respawnOverride == "ANYBLANK")
			return NULL;

		UServerData target = config.GetServer(respawnOverride, false);
		// Blank-IP target would auto-redirect the player to an empty address in a loop with
		// no menu fallback - treat it as no override so the normal respawn flow runs
		if (!target || target.IP == "") return NULL;

		// Make sure the target doesn't have its own RespawnServer pointing elsewhere
		if (target.RespawnServer != "" && !target.Is(target.RespawnServer))
			return NULL;
		
		return new RespawnServerEntry(target.Name, target.Map, target.IP, target.Port, target.Password, target.QueryPort, false);
	}
	
	// Returns the single non-current eligible server if exactly one exists, otherwise NULL
	static RespawnServerEntry GetSingleEligibleServer()
	{
		autoptr array<ref RespawnServerEntry> entries = BuildEligibleServers();
		RespawnServerEntry result = NULL;
		int otherCount = 0;
		for (int i = 0; i < entries.Count(); i++)
		{
			if (!entries.Get(i).IsCurrentServer)
			{
				otherCount++;
				result = entries.Get(i);
			}
		}
		if (otherCount == 1)
			return result;
		return NULL;
	}
	
	// --- Click handling ---
	
	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (w == m_VanillaRespawn)
		{
			MLLog.Info("RespawnServerMenu: RESPAWN HERE clicked - continuing vanilla flow");
			// Defer destruction to avoid destroying ourselves while inside event handler
			if (m_InGameMenu)
				GetGame().GetCallQueue(CALL_CATEGORY_GUI).Call(m_InGameMenu.MapLink_ContinueVanillaRespawn);
			return true;
		}
		return false;
	}
	
	// --- Hover handling (DayZ-style: white text → red on hover) ---
	
	override bool OnMouseEnter(Widget w, int x, int y)
	{
		if (w == m_VanillaRespawn)
		{
			ColorHighlight(m_VanillaRespawn);
			return true;
		}
		return false;
	}
	
	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		if (w == m_VanillaRespawn)
		{
			ColorNormal(m_VanillaRespawn);
			return true;
		}
		return false;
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
		if (!entry) return;
		
		if (entry.IsCurrentServer)
		{
			MLLog.Info("RespawnServerMenu: Current server selected - vanilla flow");
			if (m_InGameMenu)
				GetGame().GetCallQueue(CALL_CATEGORY_GUI).Call(m_InGameMenu.MapLink_ContinueVanillaRespawn);
			return;
		}
		
		MLLog.Info("RespawnServerMenu: Redirecting to " + entry.Name + " @ " + entry.IP + ":" + entry.Port.ToString());
		UServerData serverData = new UServerData(entry.IP, entry.Port, entry.Password);
		serverData.Name = entry.Name;
		
		GetDayZGame().HiveSetReconnectTo(serverData);
		g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).Call(g_Game.DisconnectSessionForce);
	}
}
