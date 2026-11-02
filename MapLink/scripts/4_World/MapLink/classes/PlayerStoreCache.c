ref MLPlayerStoreCache m_MLPlayerStoreCache;

//Login load state per GUID: the API answer is asynchronous and ClientNew must not spawn a
//fresh character while the real record is still in flight or the API is down
enum MLLoadState {
	PENDING,
	LOADED,
	EMPTY,
	FAILED
}

class MLPlayerStoreCache
{
    
    autoptr map<string, autoptr PlayerDataStore> m_PlayerDBQue = new map<string, autoptr PlayerDataStore>;
    autoptr map<string, int> m_LoadState = new map<string, int>;

	void Add(string oid, PlayerDataStore data){
		m_PlayerDBQue.Set(oid, data);
		m_LoadState.Set(oid, MLLoadState.LOADED);
	}
	
	void Remove(string oid){
		m_PlayerDBQue.Remove(oid);
		m_LoadState.Remove(oid);
	}
	
	void SetState(string oid, int state){
		m_LoadState.Set(oid, state);
	}
	
	int GetState(string oid){
		int state;
		if (m_LoadState.Find(oid, state)){
			return state;
		}
		return MLLoadState.EMPTY;
	}
 
	bool Check(string oid){
		return m_PlayerDBQue.Contains(oid);
	}
	
	bool Find(string oid, out PlayerDataStore data){
		return m_PlayerDBQue.Find(oid, data);
	}
}
