// Carries the vanilla OnStoreSave stream (and every mod's data loaded before MapLink) inside
// the API record, so other mods need no MapLink hooks at all. The stream has no byte access
// from script, so it is read back as 4-byte ints: an array of ints, never one giant string.
//
// ponytail: assumes the BIN serializer is untyped (an int reads back any 4 bytes). Ok() proves
// that once per boot with a mixed-type round trip; if it fails the feature is simply off and
// PlayerBase falls back to the hand-rolled fields.
class MLStoreCapture {

	protected static int s_State = -1; // -1 untested, 0 off, 1 on

	static bool Ok(){
		if (s_State < 0){
			if (SelfTest()){
				s_State = 1;
				MLLog.Info("StoreCapture self-test passed - vanilla store is carried in the API record");
			} else {
				s_State = 0;
				MLLog.Err("StoreCapture self-test FAILED - serializer is not word-readable, falling back to hand-rolled player fields");
			}
		}
		return s_State == 1;
	}

	//Pads one int so trailing bytes land in a full word, then reads the whole buffer as ints
	static TIntArray ToWords(ScriptReadWriteContext rw){
		TIntArray words = new TIntArray;
		if (!rw) return words;
		rw.GetWriteContext().Write(0);
		ParamsReadContext r = rw.GetReadContext();
		int v;
		while (r.Read(v)){
			words.Insert(v);
		}
		return words;
	}

	static ScriptReadWriteContext FromWords(TIntArray words){
		ScriptReadWriteContext rw = new ScriptReadWriteContext;
		if (!words) return rw;
		ParamsWriteContext w = rw.GetWriteContext();
		for (int i = 0; i < words.Count(); i++){
			w.Write(words.Get(i));
		}
		return rw;
	}

	//Mixed types through the int round trip: fails if the stream is typed or the read cursor
	//does not start at the beginning
	static bool SelfTest(){
		ScriptReadWriteContext a = new ScriptReadWriteContext;
		ParamsWriteContext w = a.GetWriteContext();
		w.Write(123456789);
		w.Write(1.5);
		w.Write("MapLink");
		w.Write(true);
		w.Write("1 2 3");
		w.Write(-7);
		TIntArray words = ToWords(a);
		if (words.Count() < 6) return false;
		ParamsReadContext r = FromWords(words).GetReadContext();
		int i;
		float f;
		string s;
		bool b;
		vector vec;
		int j;
		if (!r.Read(i) || i != 123456789) return false;
		if (!r.Read(f) || f != 1.5) return false;
		if (!r.Read(s) || s != "MapLink") return false;
		if (!r.Read(b) || !b) return false;
		if (!r.Read(vec) || vec != "1 2 3") return false;
		if (!r.Read(j) || j != -7) return false;
		return true;
	}
}
