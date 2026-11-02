class CfgPatches
{
	class MapLink
	{
		requiredVersion=0.1;
		requiredAddons[]={
			"UFramework"
		};
	};
};

class CfgMods
{
	class MapLink
	{
		dir="MapLink";
        name="MapLink";
        credits="DaemonForge, Iceblade, Dumpgrah";
        author="DaemonForge";
        authorID="0";
        version="1.0";
        extra=0;
        type="mod";
        defines[]={"MAPLINK"};
	    dependencies[]={ "Game", "World", "Mission"};
	    class defs
	    {

			class imageSets
			{
				files[]=
				{
					"MapLink/gui/maplink_icons.imageset",
					"MapLink/gui/maplink_money.imageset"
				};
			};
			class gameScriptModule
            {
				value = "";
                files[]={
					"MapLink/scripts/3_Game"
				};
            };
			class worldScriptModule
            {
                value="";
                files[]={
					"MapLink/scripts/4_World"
				};
            };

	        class missionScriptModule
            {
                value="";
                files[]={
					"MapLink/scripts/5_Mission"
				};
            };
        };
    };
};