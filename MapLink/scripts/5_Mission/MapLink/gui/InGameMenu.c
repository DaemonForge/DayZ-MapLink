modded class InGameMenu
{
	protected ref RespawnServerMenu m_MapLinkRespawn;

	// Override OnClick_Respawn to show server selection BEFORE RespawnDialogue
	override void OnClick_Respawn()
	{
		MLLog.Info("InGameMenu.OnClick_Respawn called");

		// Guard against double-open
		if (m_MapLinkRespawn)
		{
			MLLog.Info("InGameMenu.OnClick_Respawn: Server selection already open");
			return;
		}

		// If player is alive+unconscious, let vanilla handle the confirmation dialog first
		Man player = GetGame().GetPlayer();
		if (player && player.IsUnconscious() && !player.IsDamageDestroyed())
		{
			MLLog.Info("InGameMenu.OnClick_Respawn: Player unconscious, vanilla dialog");
			super.OnClick_Respawn();
			return;
		}

		// Player is dead. Built once here and handed to the menu - BuildEligibleServers fills
		// a caller-owned array, so this local is the only owner until the menu takes it.
		array<ref RespawnServerEntry> entries = new array<ref RespawnServerEntry>;
		RespawnServerMenu.BuildEligibleServers(entries);

		// Only worth a picker when there's somewhere else to go - a list holding just this
		// server is the vanilla respawn with extra clicks
		if (RespawnServerMenu.CountOtherServers(entries) > 0)
		{
			MLLog.Info("InGameMenu.OnClick_Respawn: Showing server selection overlay");
			MapLink_HideMenuWidgets();
			m_MapLinkRespawn = new RespawnServerMenu(layoutRoot, this, entries);
			return;
		}

		MLLog.Info("InGameMenu.OnClick_Respawn: No other servers, vanilla flow");
		super.OnClick_Respawn();
	}

	// Called by RespawnServerMenu when the CURRENT server is picked (deferred via CallQueue)
	void MapLink_ContinueVanillaRespawn()
	{
		MLLog.Info("InGameMenu.MapLink_ContinueVanillaRespawn");
		m_MapLinkRespawn = NULL; // destroys overlay (Unlinks root widget in destructor)
		MapLink_ShowMenuWidgets();
		super.OnClick_Respawn(); // proceed with vanilla flow (RespawnDialogue or direct respawn)
	}

	// Called by RespawnServerMenu when another server is picked (deferred via CallQueue).
	// Plain fields, not the entry: the overlay that owns the entry list is freed below.
	void MapLink_RespawnOnServer(string name)
	{
		MLLog.Info("InGameMenu.MapLink_RespawnOnServer: " + name);
		// Drop the overlay while layoutRoot is still alive - Unlink() during the disconnect
		// teardown runs against a widget tree the engine may already have freed
		m_MapLinkRespawn = NULL;
		MapLink_ShowMenuWidgets();
		RespawnServerMenu.RedirectTo(name);
	}

	// Hide all existing InGameMenu children so only our overlay is visible
	protected void MapLink_HideMenuWidgets()
	{
		Widget child = layoutRoot.GetChildren();
		while (child)
		{
			child.Show(false);
			child = child.GetSibling();
		}
	}

	// Restore InGameMenu children (UpdateGUI will fix conditional visibility on next frame)
	protected void MapLink_ShowMenuWidgets()
	{
		Widget child = layoutRoot.GetChildren();
		while (child)
		{
			child.Show(true);
			child = child.GetSibling();
		}
	}
}
