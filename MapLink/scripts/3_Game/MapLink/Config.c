typedef array<autoptr MapLinkCurrency> TMapLinkCurrencyArray;
typedef array<autoptr MapLinkDepaturePoint> TMapLinkDepaturePointArray;;
typedef array<autoptr MapLinkArrivalPoint> TMapLinkArrivalPointArray;
typedef array<autoptr UServerData> TMapLinkServerDataArray;

class MapLinkConfig extends UFConfigBase {

	string ConfigVersion = "0";
	static string CurrentVersion = "0";

	autoptr TMapLinkServerDataArray Servers = new TMapLinkServerDataArray;
	autoptr TMapLinkArrivalPointArray ArrivalPoints = new TMapLinkArrivalPointArray;
	autoptr TMapLinkDepaturePointArray DepaturePoints = new TMapLinkDepaturePointArray;
	autoptr TMapLinkCurrencyArray Currencies = new TMapLinkCurrencyArray;

	//0 = errors only, 1 = +log, 2 = +info, 3 = +debug. API posting is a REST call per line,
	//so it defaults to errors only
	int LogLevel_File = 2;
	int LogLevel_API = 0;


	static float MAX_DEPATUREPOINT_DISTANCE = 20;

	static float MAX_DEPATUREPOINTANY_DISTANCE = 0.7;


	override void SetDefaults(){
		/*

		  This is to set the defaults for the mod before requesting a load so that way
		if it doesn't exsit the API will create the file

		*/
		// Clear first: Load() can run repeatedly (refresh/retry) and a failed load leaves
		// these arrays populated - without clearing, placeholders stack up on every attempt
		Servers.Clear();
		DepaturePoints.Clear();
		ArrivalPoints.Clear();
		Currencies.Clear();
		Servers.Insert(new UServerData(""));
		DepaturePoints.Insert(new MapLinkDepaturePoint("Demo000"));
		ArrivalPoints.Insert(new MapLinkArrivalPoint("Demo000"));
		Currencies.Insert(new MapLinkCurrency(-1));
		Currencies.Insert(new MapLinkCurrency(-2));
	}

	override void OnDataReceive(){
		SetDataReceived();
		m_EverReceived = true;
		m_CurrentNameCache = ""; // config content may have changed - re-resolve on next use
		if (!ConfigVersion || ConfigVersion != CurrentVersion){
			ConfigVersion = CurrentVersion;
			Save(); //Resave the upgrade Version Back to the server
		}
		MLLog.SetLogLevels(LogLevel_File, LogLevel_API);
		MLLog.Info("Config loaded: " + Servers.Count() + " servers, " + ArrivalPoints.Count() + " arrival points, " + DepaturePoints.Count() + " departure points, " + Currencies.Count() + " currencies");
		if (g_Game.IsServer() && !GetServer(UFConfig().ServerID, false)){
			MLLog.Err("This server's ID '" + UFConfig().ServerID + "' has no entry in the MapLink Servers config - transfers and respawn redirects will NOT work until it is added");
		}
		if (Currencies && Currencies.Count()){
			for (int i = 0; i < Currencies.Count(); i++){
				autoptr TStringIntMap currenciesMap = new TStringIntMap;
				for (int j = 0; j < Currencies.Get(i).MoneyValues.Count(); j++){
					currenciesMap.Insert(Currencies.Get(i).MoneyValues.Get(j).Item, Currencies.Get(i).MoneyValues.Get(j).Value);
				}
				UCurrency registered = UCurrency.Register(Currencies.Get(i).Name, currenciesMap);
				if (registered){
					registered.SetCanUseRuined(Currencies.Get(i).CanUseRuinedBills);
				}
			}
		}
		Validate();
		if (g_Game.IsServer()){
			SaveClientCopy();
		}
	}

	// Clients load this copy instead of the real doc: GlobalsLoad hands the caller the whole
	// document, which would put every server password on every client
	[NonSerialized()]
	protected string m_LastClientJson = "";

	protected void SaveClientCopy(){
		MapLinkConfig copy;
		if (!UJSONHandler<MapLinkConfig>.FromString(ToJson(), copy) || !copy){
			MLLog.Err("Could not build the client config copy");
			return;
		}
		for (int i = 0; i < copy.Servers.Count(); i++){
			if (copy.Servers.Get(i)){
				copy.Servers.Get(i).Password = "";
			}
		}
		string json = copy.ToJson();
		if (json == m_LastClientJson){
			return;
		}
		m_LastClientJson = json;
		UF().Rest().GlobalsSave(MAPLINK_CLIENT_GLOBALS, json);
	}

	// Once a config problem has been reported, don't re-Err on every 90s reload - one crash-log
	// entry per boot per problem class is signal; hundreds are noise.
	// NonSerialized is load-bearing: the stored doc contains this field (serialized by an
	// older build), so every reload's FromString would reset it to false and re-Err forever.
	[NonSerialized()]
	protected bool m_WarnedConfigProblems = false;

	void Validate(){
		// Server-only: these are admin-actionable and Err writes to the crash log, so don't
		// spam every connecting client with them.
		if (!g_Game.IsServer()) return;
		if (m_WarnedConfigProblems) return;
		bool foundProblem = false;
		int i;
		int j;
		// An older settings-page build could add currencies WITHOUT an ID; a missing JSON ID
		// deserializes as 0, silently colliding with the first currency. Duplicate IDs make
		// AcceptedCurrencyId lookups ambiguous and portal deletes miss.
		if (Currencies){
			for (i = 0; i < Currencies.Count(); i++){
				if (!Currencies.Get(i)) continue;
				for (j = i + 1; j < Currencies.Count(); j++){
					if (Currencies.Get(j) && Currencies.Get(i).ID == Currencies.Get(j).ID){
						MLLog.Err("Currencies '" + Currencies.Get(i).Name + "' and '" + Currencies.Get(j).Name + "' share ID " + Currencies.Get(i).ID + " - fix the IDs in the MapLink settings page or one will be unusable");
						foundProblem = true;
					}
				}
			}
		}
		// GetServer matches Name OR ServerID (first hit wins), so a ServerID colliding with
		// another entry's Name/ServerID silently resolves by array order - misrouting
		// transfers and respawn redirects. Warn loudly instead.
		if (Servers){
			for (i = 0; i < Servers.Count(); i++){
				UServerData a = Servers.Get(i);
				if (!a) continue;
				if (a.Map == ""){
					MLLog.Err("Server '" + a.Name + "' has no Map set - the departure UI cannot show where it leads");
					foundProblem = true;
				}
				// A Servers entry saved by an older settings page has no QueryPort field, which
				// deserializes to 0 - the departure UI then HIDES the online/offline status for
				// that server with no error anywhere. Same for a blank IP (breaks status + travel).
				if (a.QueryPort <= 0){
					MLLog.Err("Server '" + a.Name + "' has no QueryPort - server status will not show on departure terminals; set it in the MapLink settings page");
					foundProblem = true;
				}
				if (a.IP == ""){
					MLLog.Err("Server '" + a.Name + "' has no IP - status and travel to it cannot work; set it in the MapLink settings page");
					foundProblem = true;
				}
				for (j = i + 1; j < Servers.Count(); j++){
					UServerData b = Servers.Get(j);
					if (!b) continue;
					if ((a.ServerID != "" && (a.ServerID == b.Name || a.ServerID == b.ServerID)) || (b.ServerID != "" && b.ServerID == a.Name)){
						MLLog.Err("Server entries '" + a.Name + "' and '" + b.Name + "' have colliding Name/ServerID values - lookups will resolve to whichever is first; fix them in the MapLink settings page");
						foundProblem = true;
					}
				}
			}
		}
		// Cross references: a departure point offering an arrival point that does not exist, or
		// a spawn point on a server that does not exist, used to be a client NULL crash or a
		// player bounced back on arrival
		for (i = 0; i < DepaturePoints.Count(); i++){
			MapLinkDepaturePoint dp = DepaturePoints.Get(i);
			if (!dp) continue;
			for (j = 0; j < dp.ArrivalPoints.Count(); j++){
				if (dp.ArrivalPoints.Get(j) && !FindArrivalPoint(dp.ArrivalPoints.Get(j).ArrivalPointName)){
					MLLog.Err("Departure point '" + dp.DisplayName + "' offers arrival point '" + dp.ArrivalPoints.Get(j).ArrivalPointName + "' which does not exist in ArrivalPoints");
					foundProblem = true;
				}
			}
		}
		for (i = 0; i < ArrivalPoints.Count(); i++){
			MapLinkArrivalPoint ap = ArrivalPoints.Get(i);
			if (!ap) continue;
			for (j = 0; j < ap.SpawnPoints.Count(); j++){
				MapLinkSpawnPoint sp = ap.SpawnPoints.Get(j);
				if (!sp) continue;
				if (!GetServer(sp.ServerName, false)){
					MLLog.Err("Arrival point '" + ap.Name + "' has a spawn point on server '" + sp.ServerName + "' which is not in Servers");
					foundProblem = true;
				}
				if (sp.Positions.Count() == 0){
					MLLog.Err("Arrival point '" + ap.Name + "' spawn point on '" + sp.ServerName + "' has no Positions - arrivals there will be bounced back");
					foundProblem = true;
				}
			}
		}
		for (i = 0; i < Servers.Count(); i++){
			UServerData rs = Servers.Get(i);
			if (!rs || rs.RespawnServer == "" || rs.RespawnServer == "ANYBLANK" || rs.Is(rs.RespawnServer)) continue;
			if (!GetRespawnTarget(rs)){
				MLLog.Err("Server '" + rs.Name + "' RespawnServer '" + rs.RespawnServer + "' loops back to it or names a server not in Servers - dead players will respawn on '" + rs.Name + "' instead");
				foundProblem = true;
			}
		}
		if (foundProblem){
			m_WarnedConfigProblems = true;
		}
	}


	// True once ANY load has succeeded - defaults must only apply before the first receive,
	// or a transient failed refresh would wipe a previously-good config down to placeholders
	[NonSerialized()]
	protected bool m_EverReceived = false;

	override void Load(){
		if (!m_EverReceived){
			SetDefaults();
		}
		m_DataReceived = false;
		//Set the Defaults so that way, when you load if this its the server Requesting the data it will create it based on the defaults
		string key = MAPLINK_CLIENT_GLOBALS;
		if (g_Game.IsServer()){
			key = "MapLink";
		}
		UF().Rest().GlobalsLoad(key, this, this.ToJson());
	}


	override void Save(){
		if (g_Game.IsServer()){
			UF().Rest().GlobalsSave("MapLink", this.ToJson());
		}
	}


	override string ToJson(){
		return UJSONHandler<MapLinkConfig>.ToString(this);
	}

	// This is called by the API System on the successfull response from the API
	override void OnSuccess(string data, int dataSize) {
		if (UJSONHandler<MapLinkConfig>.FromString(data, this)){
			OnDataReceive();
		} else {
			MLLog.Err("CallBack Failed errorCode: Invalid Data");
			ScheduleRetry();
		}
	}

	// A failed config load was previously SILENT (base OnError just clears the callback),
	// leaving the config stuck on placeholder defaults with no retry - every dependent
	// lookup (GetServer etc.) then fails until a mission restart
	[NonSerialized()]
	protected bool m_RetryScheduled = false;

	override void OnError(int errorCode) {
		super.OnError(errorCode);
		MLLog.Err("Config load failed (error " + errorCode + ") - retrying in 60s");
		ScheduleRetry();
	}

	override void OnTimeout() {
		super.OnTimeout();
		MLLog.Err("Config load timed out - retrying in 60s");
		ScheduleRetry();
	}

	protected void ScheduleRetry(){
		if (m_RetryScheduled) return;
		m_RetryScheduled = true;
		g_Game.GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(this.RetryLoad, 60000, false);
	}

	protected void RetryLoad(){
		m_RetryScheduled = false;
		MLLog.Info("Retrying config load");
		Load();
	}

	MapLinkDepaturePoint GetDepaturePoint(vector Pos){
		float closestPointDistance = MAX_DEPATUREPOINT_DISTANCE;
		int closestPointIndex = -1;
		for (int i = 0; i < DepaturePoints.Count(); i++){
			float curPointDistance = vector.Distance( DepaturePoints.Get(i).Position, Pos);
			if (curPointDistance < closestPointDistance){
				closestPointIndex = i;
				closestPointDistance = curPointDistance;
			}
		}
		if (closestPointIndex >= 0){
			return MapLinkDepaturePoint.Cast(DepaturePoints.Get(closestPointIndex));
		}
		//Silent: called from ActionCondition every frame near terminals - callers handle NULL
		return NULL;
	}


	bool IsDepaturePoint(string type, vector pos){
		for (int i = 0; i < DepaturePoints.Count(); i++){
			if (DepaturePoints.Get(i).TerminalType == type && vector.Distance( DepaturePoints.Get(i).Position, pos) < MAX_DEPATUREPOINTANY_DISTANCE){
				return true;
			}
		}
		return false;

	}


	MapLinkDepaturePoint GetDepaturePointAny(string type, vector pos){
		for (int i = 0; i < DepaturePoints.Count(); i++){
			if (DepaturePoints.Get(i).TerminalType == type && vector.Distance( DepaturePoints.Get(i).Position, pos) <= MAX_DEPATUREPOINTANY_DISTANCE){
				return MapLinkDepaturePoint.Cast(DepaturePoints.Get(i));
			}
		}
		return NULL;
	}


	// Spawn points and protection times reference servers by their config NAME, but the
	// runtime identifies this server by UFConfig().ServerID - resolve the ID to the config
	// entry's Name (via the ServerID field or an exact Name match) before matching.
	// Cached per config load: called per spawn point during login bursts.
	[NonSerialized()]
	protected string m_CurrentNameCache = "";

	string CurrentServerName(){
		if (m_CurrentNameCache != ""){
			return m_CurrentNameCache;
		}
		UServerData cur = GetServer(UFConfig().ServerID, false);
		if (cur && cur.Name != ""){
			m_CurrentNameCache = cur.Name;
			return m_CurrentNameCache;
		}
		return UFConfig().ServerID;
	}

	MapLinkSpawnPointPos SpawnPointPos(string arrivalPoint){
		return GetSpawnPointPos(CurrentServerName(), arrivalPoint);
	}

	int GetProtectionTime(string arrivalPoint){
		for (int i = 0; i < ArrivalPoints.Count(); i++){
			//Print("GetProtectionTime - Is: " + arrivalPoint + " -> " + ArrivalPoints.Get(i).Name);
			if (ArrivalPoints.Get(i).Name == arrivalPoint){
				return ArrivalPoints.Get(i).ProtectionTime(CurrentServerName());
			}
		}
		MLLog.Err("GetProtectionTime - Failed to Get Protection Time for " + arrivalPoint);
		return -1;
	}

	MapLinkSpawnPointPos GetSpawnPointPos(string serverName, string arrivalPoint){
		for (int i = 0; i< ArrivalPoints.Count(); i++){
			if (ArrivalPoints.Get(i).Name == arrivalPoint){
				return MapLinkSpawnPointPos.Cast(ArrivalPoints.Get(i).GetSpawnPos(serverName));
			}
		}
		MLLog.Err("GetSpawnPointPos - Failed to Get SpawnPoint for " + arrivalPoint + " on " + serverName);
		return NULL;
	}

	UServerData GetServer(string serverName, bool warnIfMissing = true){
		for(int i = 0; i < Servers.Count(); i++){
			if (Servers.Get(i) && Servers.Get(i).Is(serverName)){
				return UServerData.Cast(Servers.Get(i));
			}
		}
		// Quiet mode is fully silent: it runs on hot paths (per spawn point, per respawn) and
		// OnDataReceive already logs the missing-current-server condition once per load
		if (warnIfMissing){
			MLLog.Err("GetServer - Failed to Get Server Data for " + serverName);
		}
		return NULL;
	}


	MapLinkArrivalPoint FindArrivalPoint(string arrivalPoint){
		for (int i = 0; i< ArrivalPoints.Count(); i++){
			if(ArrivalPoints.Get(i) && ArrivalPoints.Get(i).Name == arrivalPoint){
				return MapLinkArrivalPoint.Cast(ArrivalPoints.Get(i));
			}
		}
		return NULL;
	}

	MapLinkArrivalPoint GetArrivalPoint(string arrivalPoint){
		MapLinkArrivalPoint found = FindArrivalPoint(arrivalPoint);
		if (!found){
			MLLog.Err("GetArrivalPoint - Failed to Get Arrival Point Data for " + arrivalPoint);
		}
		return found;
	}

	// --- Respawn routing ---
	// RespawnServer on a server entry: "" = dead players respawn here, a server Name/ID = they
	// must respawn there, "ANYBLANK" = they pick any server that itself has no override.
	bool IsRespawnCandidate(UServerData cur, UServerData s){
		if (!s || s == cur || s.IP == "") return false;
		return (s.RespawnServer == "" || s.Is(s.RespawnServer));
	}

	//Where a dead player of `cur` is sent. NULL = they respawn on cur. Follows chained overrides
	//(A -> B -> C) a bounded number of hops; ANYBLANK resolves to the first candidate.
	UServerData GetRespawnTarget(UServerData cur){
		UServerData target = cur;
		for (int hop = 0; target && hop < 5; hop++){
			if (target.RespawnServer == "" || target.Is(target.RespawnServer)){
				break;
			}
			if (target.RespawnServer == "ANYBLANK"){
				UServerData from = target;
				target = NULL;
				for (int i = 0; i < Servers.Count(); i++){
					if (IsRespawnCandidate(from, Servers.Get(i))){
						target = Servers.Get(i);
						break;
					}
				}
				break;
			}
			target = GetServer(target.RespawnServer, false);
			//A -> B -> A: following it would bounce the dead player between servers forever
			if (target == cur){
				break;
			}
		}
		if (!target || target == cur){
			return NULL;
		}
		return target;
	}


	string GetNiceMapName(string worldName){
		if (worldName == ""){
			return "Unknown";
		}
		string LowerWorldName = worldName;
		LowerWorldName.ToLower();
		switch (LowerWorldName){
			case "enoch":
				return "Livonia";
			case "enochgloom":
				return "Livonia";
			case "chernarusplus":
				return "Chernarus";
			case "chernarusplusgloom":
				return "Chernarus";
			case "deerisle":
				return "Deer Isle";
			case "chiemsee":
				return "Chiemsee";
			case "rostow":
				return "Rostow";
			case "namalsk":
				return "Namalsk";
			case "esseker":
				return "Esseker";
			case "sakhal":
				return "Sakhal";
		}
		string FirstLeter = worldName.Substring(0,1);
		FirstLeter.ToUpper();
		worldName.Set(0, FirstLeter);
		return worldName;
	}

	string GetCostIcon(int id){
		for (int i = 0; i < Currencies.Count(); i++){
			if (Currencies.Get(i).ID == id){
				string icon = Currencies.Get(i).Icon;
				if (icon.Contains(".paa") || icon.Contains("set:") || icon.Contains(".edds") ){
					return icon;
				}
				return "set:maplink_money image:"+icon;
			}
		}
		return "set:maplink_money image:dollar";
	}


	MapLinkCurrency GetCurrency(int id){

		for (int i = 0; i < Currencies.Count(); i++){
			if (Currencies.Get(i).ID == id){
				return Currencies.Get(i);
			}
		}
		return NULL;
	}

	string GetCurrencyKey(int id){
		MapLinkCurrency currency = GetCurrency(id);
		if (currency){
			return currency.Name;
		}
		return "";
	}

	// No destructor: arrays are autoptr and auto-release; force-`delete` dangles
	// refs still held by open menus/widgets -> heap corruption at teardown.
}


static ref MapLinkConfig m_MapLinkConfig;
static MapLinkConfig GetMapLinkConfig(){
	if (!m_MapLinkConfig){
		m_MapLinkConfig = new MapLinkConfig;
	}
	return m_MapLinkConfig;
}