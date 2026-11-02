class MapLinkCountTimerWidget  extends ScriptedWidgetEventHandler {

	static string 				m_LayoutPath = "MapLink/gui/layouts/UnderProtectionInfo.layout";

	autoptr Widget					m_Root;

	autoptr TextWidget 				m_Time;

	autoptr Timer 						m_Timer;
	int 						m_CurrentTime = 0;

	void MapLinkCountTimerWidget(){
		CreateWidget();
	}

	protected void CreateWidget(){
		m_Root	= Widget.Cast(g_Game.GetWorkspace().CreateWidgets(m_LayoutPath));
		m_Time	= TextWidget.Cast(m_Root.FindAnyWidget("Timer"));
		m_Root.SetHandler(this);
	}

	void ~MapLinkCountTimerWidget(){
		if (m_Root){
			// Unlink, not just hide: the widget is workspace-parented, so hiding
			// alone would strand it (and its dangling SetHandler) until game exit
			m_Root.Unlink();
			m_Root = null;
		}
		if (m_Timer ){
			if ( m_Timer.IsRunning()){
				m_Timer.Stop();
			}
		}
	}

	void Start(int time){
		if (!m_Root) {
			CreateWidget();
		}
		if (!m_Timer) {
			m_Timer = new Timer();
		}
		if (m_Timer.IsRunning()) {
			m_Timer.Stop();
		}
		m_CurrentTime = time;
		m_Time.SetText(m_CurrentTime.ToString());
		m_Root.Show(true);
		m_Timer.Run(1, this, "StepTimer", NULL, true);
	}

	protected void StepTimer(){
		m_Time.SetText(string.ToString(--m_CurrentTime));
		if (m_CurrentTime < 0){
			m_Timer.Stop();
			m_Root.Show(false);
		}
	}

	void Stop(){
		if (m_Timer){
			m_Timer.Stop();
		}
		if (m_Root){
			m_Root.Show(false);
		}
	}
}