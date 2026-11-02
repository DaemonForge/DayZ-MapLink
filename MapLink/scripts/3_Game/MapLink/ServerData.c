class UServerData extends Managed {

	string Name;
	// This server's UFramework.json ServerID (e.g. "uf1-chernarus"). Name stays the friendly
	// display/reference name used by spawn points and the UI; ServerID lets runtime lookups
	// keyed by UFConfig().ServerID resolve without forcing admins to rename everything.
	string ServerID = "";
	string Map;
	string IP;
	int Port = 2302;
	int QueryPort = 27016;
	string Password = "";
	string RespawnServer = "";
	autoptr TStringArray ItemBlacklist = new TStringArray;

	void UServerData(string ip, int port = 2302, string password = ""){
		IP = ip;
		Port = port;
		Password = password;
	}

	// True when this entry is referenced by either its friendly Name or its ServerID
	bool Is(string nameOrId){
		if (nameOrId == "") return false;
		return (Name == nameOrId || ServerID == nameOrId);
	}

	bool IsItemBlacklisted(string itemType){
		if (!ItemBlacklist || ItemBlacklist.Count() == 0){
			return false;
		}
		string lowerType = itemType;
		lowerType.ToLower();
		for (int i = 0; i < ItemBlacklist.Count(); i++){
			string pattern = ItemBlacklist.Get(i);
			pattern.ToLower();
			if (pattern == ""){
				continue;
			}
			// Exact class name, or "Prefix*" wildcard. A bare substring match blocked far more
			// than intended ("Mag" matched every magazine AND every item containing "mag")
			if (lowerType == pattern){
				return true;
			}
			int starAt = pattern.Length() - 1;
			if (starAt > 0 && pattern.Substring(starAt, 1) == "*" && lowerType.IndexOf(pattern.Substring(0, starAt)) == 0){
				return true;
			}
			// Inheritance match: check if item inherits from the pattern class
			if (g_Game.IsKindOf(itemType, pattern)){
				return true;
			}
		}
		return false;
	}

	string FindFirstBlacklistedItem(Man player){
		if (!player || !ItemBlacklist || ItemBlacklist.Count() == 0){
			return "";
		}
		array<EntityAI> items = new array<EntityAI>;
		player.GetInventory().EnumerateInventory(InventoryTraversalType.LEVELORDER, items);
		for (int i = 0; i < items.Count(); i++){
			EntityAI item = items.Get(i);
			if (item && IsItemBlacklisted(item.GetType())){
				return item.GetType();
			}
		}
		return "";
	}

	string GetItemDisplayName(string className){
		string displayName = className;
		if (GetGame()){
			string path = "CfgVehicles " + className + " displayName";
			if (GetGame().ConfigIsExisting(path)){
				GetGame().ConfigGetText(path, displayName);
			}
		}
		if (displayName == ""){
			displayName = className;
		}
		return displayName;
	}

	static void SendRedirectRPC(UServerData serverData, PlayerIdentity identity){
		if (!serverData || !identity) return;
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(serverData.Name);
		rpc.Write(serverData.IP);
		rpc.Write(serverData.Port);
		rpc.Write(serverData.Password);
		rpc.Send(null, MAPLINK_REDIRECTKICKED, true, identity);
	}

	static UServerData ReadFromRPC(ParamsReadContext ctx){
		string name, ip, password;
		int port;
		if (ctx.Read(name) && ctx.Read(ip) && ctx.Read(port) && ctx.Read(password)){
			UServerData serverData = new UServerData(ip, port, password);
			serverData.Name = name;
			return serverData;
		}
		return null;
	}
}
