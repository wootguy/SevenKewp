#include "extdll.h"
#include "util.h"
#include "CWorld.h"
#include "nodes.h"
#include "env/CSoundEnt.h"
#include "hlds_hooks.h"
#include "decals.h"
#include "skill.h"
#include "effects.h"
#include "CBasePlayer.h"
#include "gamerules.h"
#include "teamplay_gamerules.h"
#include "bodyque.h"
#include "PluginManager.h"
#include "sentences.h"

extern CGraph WorldGraph;
extern DLL_GLOBAL	int			gDisplayTitle;
extern uint64_t g_levelChangePluginTime;
extern bool g_checkExplSounds;

bool g_freeRoam;

extern void W_Precache(void);
void PM_InitTextureTypes();
int LoadCustomMaterials(const char* fpath);

// moved CWorld class definition to cbase.h
//=======================
// CWorld
//
// This spawns first when each level begins.
//=======================

LINK_ENTITY_TO_CLASS(worldspawn, CWorld)

#define SF_WORLD_DARK		0x0001		// Fade from black at startup
#define SF_WORLD_TITLE		0x0002		// Display game title at startup
#define SF_WORLD_FORCETEAM	0x0004		// Force teams

extern DLL_GLOBAL BOOL		g_fGameOver;
float g_flWeaponCheat;

void CWorld::Spawn(void)
{
	g_fGameOver = FALSE;
	Precache();
	g_flWeaponCheat = CVAR_GET_FLOAT("sv_cheats");  // Is the impulse 101 command allowed?

	g_freeRoam = m_freeRoam;
}

void CWorld::loadReplacementFiles() {
	const char* gmrPath = "hlcoop.gmr";
	const char* gsrPath = "hlcoop.gsr";
	static uint64_t lastEditTimeGmr = 0;
	static uint64_t lastEditTimeGsr = 0;

	std::string mpath = getGameFilePath(gmrPath);
	std::string spath = getGameFilePath(gsrPath);

	if (mpath.empty()) {
		g_modelReplacementsMod.clear();
		ALERT(at_warning, "Missing replacement file: %s\n", gmrPath);
	}
	if (spath.empty()) {
		g_soundReplacementsMod.clear();
		ALERT(at_warning, "Missing replacement file: %s\n", gsrPath);
	}

	uint64_t editTimeGmr = getFileModifiedTime(mpath.c_str());
	uint64_t editTimeGsr = getFileModifiedTime(spath.c_str());

	if (lastEditTimeGmr != editTimeGmr) {
		lastEditTimeGmr = editTimeGmr;
		loadReplacementFile(gmrPath, g_modelReplacementsMod);
	}

	if (lastEditTimeGsr != editTimeGsr) {
		lastEditTimeGsr = editTimeGsr;
		loadReplacementFile(gsrPath, g_soundReplacementsMod);
	}

	g_modelReplacementsMap.clear();
	if (m_globalModelList) {
		const char* mapGmrPath = UTIL_VarArgs("models/%s/%s", STRING(gpGlobals->mapname), STRING(m_globalModelList));
		g_modelReplacementsMap = loadReplacementFile(mapGmrPath);
	}

	g_soundReplacementsMap.clear();
	if (m_globalSoundList) {
		const char* mapGsrPath = UTIL_VarArgs("sound/%s/%s", STRING(gpGlobals->mapname), STRING(m_globalSoundList));
		g_soundReplacementsMap = loadReplacementFile(mapGsrPath);
	}

	// map models/sounds have priority over mod models
	StringMap& modelReplacementsMap = g_replacementFiles[g_modelReplacementsMap];
	g_modelReplacements.clear();
	g_modelReplacements.putAll(g_modelReplacementsMod);
	g_modelReplacements.putAll(modelReplacementsMap);

	StringMap& soundReplacementsMap = g_replacementFiles[g_soundReplacementsMap];
	g_soundReplacements.clear();
	g_soundReplacements.putAll(g_soundReplacementsMod);
	g_soundReplacements.putAll(soundReplacementsMap);
}

void CWorld::loadSentenceFiles() {
	const char* sentPath = "sound/hlcoop/sentences.txt";
	static uint64_t lastEditTimeSent = 0;

	std::string spath = getGameFilePath(sentPath);

	if (spath.empty()) {
		g_customSentencesMod.clear();
		ALERT(at_warning, "Missing sentence file: %s\n", sentPath);
	}

	uint64_t editTimeSent = getFileModifiedTime(spath.c_str());

	if (lastEditTimeSent != editTimeSent) {
		lastEditTimeSent = editTimeSent;
		LoadSentenceFile(sentPath, g_customSentencesMod);
	}

	g_customSentencesMap.clear();
	if (m_sentenceFile) {
		LoadSentenceFile(STRING(m_sentenceFile), g_customSentencesMap);
	}

	// map models/sounds have priority over mod models
	g_customSentences.clear();
	g_customSentences.map.putAll(g_customSentencesMod.map);
	g_customSentences.map.putAll(g_customSentencesMap.map);
	g_customSentences.groups.putAll(g_customSentencesMod.groups);
	g_customSentences.groups.putAll(g_customSentencesMap.groups);

	//g_customSentences.map.printStats();
	//g_customSentences.groups.printStats();
}

// true if both maps are on the same line of the map cycle (a series), and that line has more than
// one map. A map that's alone on its line still reloads its map plugins when it restarts.
static bool IsSameMapSeries(const char* map, const char* lastMap) {
	mapcycle_item_t* cur = g_pGameRules->GetMapCyleMap(map);
	mapcycle_item_t* last = g_pGameRules->GetMapCyleMap(lastMap);

	if (!cur || !last || cur->seriesNum != last->seriesNum) {
		return false;
	}

	int seriesLength = 0;
	mapcycle_item_t* item = g_pGameRules->mapcycle.items;
	for (int i = 0; item && (item != g_pGameRules->mapcycle.items || i == 0); item = item->next, i++) {
		if (item->seriesNum == cur->seriesNum) {
			seriesLength++;
		}
	}

	return seriesLength > 1;
}

void CWorld::Precache(void)
{
#if 1
	CVAR_SET_STRING("sv_gravity", "800"); // 67ft/sec
	CVAR_SET_STRING("sv_stepsize", "18");
#else
	CVAR_SET_STRING("sv_gravity", "384"); // 32ft/sec
	CVAR_SET_STRING("sv_stepsize", "24");
#endif

	CVAR_SET_STRING("room_type", "0");// clear DSP

	InitStringDeltas();

	g_footstepVariety = 2;

	mapcycle_t oldCycle;
	oldCycle.items = NULL;

	bool sameSeries = false;

	// Set up game rules
	if (g_pGameRules)
	{
		g_pGameRules->LoadMapCycle();
		sameSeries = IsSameMapSeries(STRING(gpGlobals->mapname), g_lastMapName.c_str());

		oldCycle = g_pGameRules->mapcycle;
		delete g_pGameRules;
	}

	// map plugins stay loaded between maps of a series if the map CFG loads them again,
	// so they can keep state across the series. InstallGameRules runs the map CFG.
	g_pluginManager.BeginMapPluginLoad(sameSeries);
	g_pGameRules = InstallGameRules();
	g_pluginManager.EndMapPluginLoad();
	g_pGameRules->mapcycle = oldCycle; // map cycle persists across level changes

	g_pluginManager.UpdatePluginsFromList();
	if (pluginautoupdate.value) {
		g_pluginManager.UpdatePlugins();
	}
	loadReplacementFiles();
	loadSentenceFiles();

	const char* mapName = STRING(gpGlobals->mapname);

	g_mapConfigs.put(toLowerCase(UTIL_VarArgs("maps/%s.bsp", mapName)).c_str());

	{
		g_map_motd = "";
		int motdSz = 0;
		const char* motd_path = UTIL_VarArgs("maps/%s_motd.txt", mapName);
		uint8_t* motdDat = UTIL_LoadFile(motd_path, &motdSz);
		if (motdDat) {
			g_mapConfigs.put(toLowerCase(motd_path).c_str());
			g_map_motd = std::string((char*)motdDat, motdSz);
			delete[] motdDat;
		}
	}
	{
		g_sv_motd = "";
		int motdSz = 0;
		uint8_t* motdDat = UTIL_LoadFile(UTIL_VarArgs("server_motd.txt", mapName), &motdSz);
		if (motdDat) {
			g_sv_motd = std::string((char*)motdDat, motdSz);
			delete[] motdDat;
		}
	}

	// readme files loaded client-side
	const char* readmePath = UTIL_VarArgs("maps/%s.txt", mapName);
	g_map_has_readme = getGameFilePath(readmePath, false).size();
	if (g_map_has_readme) {
		PRECACHE_GENERIC(readmePath);
		g_mapConfigs.put(toLowerCase(readmePath).c_str());
	}

	readmePath = UTIL_VarArgs("maps/%s_readme.txt", mapName);
	g_map_has_readme2 = getGameFilePath(readmePath, false).size();
	if (g_map_has_readme2) {
		PRECACHE_GENERIC(readmePath);
		g_mapConfigs.put(toLowerCase(readmePath).c_str());
	}

	// init here so sprites can be replaced
	g_VoiceGameMgr.Init(&g_GameMgrHelper, gpGlobals->maxClients);

	//!!!UNDONE why is there so much Spawn code in the Precache function? I'll just keep it here 

	///!!!LATER - do we want a sound ent in deathmatch? (sjb)
	//pSoundEnt = CBaseEntity::Create( "soundent", g_vecZero, g_vecZero, edict() );
	pSoundEnt = GetClassPtr((CSoundEnt*)NULL);
	pSoundEnt->Spawn();

	if (!pSoundEnt)
	{
		ALERT(at_console, "**COULD NOT CREATE SOUNDENT**\n");
	}

	// init sentence group playback stuff from sentences.txt.
	// ok to call this multiple times, calls after first are ignored.

	SENTENCEG_Init();

	// init texture type array from materials.txt

	PM_InitTextureTypes();

	if (m_materialsFile) {
		std::string materials_abs_file = getGameFilePath(STRING(m_materialsFile), false);
		if (!materials_abs_file.empty()) {
			PRECACHE_GENERIC(STRING(m_materialsFile));
			int loaded = LoadCustomMaterials(materials_abs_file.c_str());
			ALERT(at_console, "Loaded %d custom materials\n", loaded);
			g_mapConfigs.put(toLowerCase(STRING(m_materialsFile)).c_str());
		}
	}

	if (m_hudFile && !getGameFilePath(STRING(m_hudFile), false).empty()) {
		PRECACHE_HUD_FILES(STRING(m_hudFile));
	}

	if (!g_bsp.loaded) {
		LoadBsp();
	}

	// the area based ambient sounds MUST be the first precache_sounds

	// player precaches     
	W_Precache();									// get weapon precaches

	ClientPrecache();

	if (mp_jump_sound.string[0] && mp_jump_sound.string[0] != '0')
		PRECACHE_SOUND_NULLENT(mp_jump_sound.string);

	const char* skyname = CVAR_GET_STRING("sv_skyname");

	if (strlen(skyname)) {
		// the engine precaches these automatically, this is here for tracking missing files
		PRECACHE_GENERIC(UTIL_VarArgs("gfx/env/%sft.tga", skyname));
		PRECACHE_GENERIC(UTIL_VarArgs("gfx/env/%sbk.tga", skyname));
		PRECACHE_GENERIC(UTIL_VarArgs("gfx/env/%slf.tga", skyname));
		PRECACHE_GENERIC(UTIL_VarArgs("gfx/env/%srt.tga", skyname));
		PRECACHE_GENERIC(UTIL_VarArgs("gfx/env/%sup.tga", skyname));
		PRECACHE_GENERIC(UTIL_VarArgs("gfx/env/%sdn.tga", skyname));

		// bmp files are also precached by the engine, but they're useless?
		// I was once told software mode uses them, but the HL25 client is happy with tga.
	}

	PRECACHE_DETAIL_TEXTURES();

	// wads are precached automatically by the engine but this is needed for tracking missing files
	if (m_wadlist) {
		std::vector<std::string> wads = splitString(STRING(m_wadlist), ";");

		for (std::string wad : wads) {
			int lastSlash = wad.find_last_of("\\/\n");
			if (lastSlash != -1) {
				wad = wad.substr(lastSlash + 1);
			}

			wad = toLowerCase(wad);

			if (wad.find(".wad") != wad.size() - 4) {
				continue;
			}

			if (wad.find("xeno.wad") != std::string::npos || wad.find("halflife.wad") != std::string::npos) {
				// bad logic copied from the engine. This explains why "nwxeno.wad" fails to transfer
				bool unexpected = wad != "xeno.wad" && wad != "halflife.wad";
				ALERT(unexpected ? at_error : at_console, "Engine blacklisted WAD: %s\n", wad.c_str());
				continue;
			}

			PRECACHE_GENERIC(wad.c_str());
		}
	}

	// sounds used from C physics code
	PRECACHE_SOUND("common/null.wav");				// clears sound channels

	PRECACHE_SOUND("items/suitchargeok1.wav");//!!! temporary sound for respawning weapons.
	PRECACHE_SOUND("items/gunpickup2.wav");// player picks up a gun.

	PRECACHE_SOUND("common/bodydrop3.wav");// dead bodies hitting the ground (animation events)
	PRECACHE_SOUND("common/bodydrop4.wav");

	g_notPrecachedModelIdx = PRECACHE_MODEL(NOT_PRECACHED_MODEL);

	if (mp_mergemodels.value) {
		PRECACHE_MODEL(MERGED_ITEMS_MODEL);
		PRECACHE_MODEL(MERGED_GIBS_MODEL);
	}

	g_Language = (int)CVAR_GET_FLOAT("sv_language");
	if (g_Language == LANGUAGE_GERMAN)
	{
		PRECACHE_MODEL("models/germangibs.mdl");
	}
	else
	{
		PRECACHE_REPLACEMENT_MODEL("models/hgibs.mdl");
		PRECACHE_REPLACEMENT_MODEL("models/agibs.mdl");
	}

	PRECACHE_SOUND("weapons/distant/crack_9mm.wav");
	PRECACHE_SOUND("weapons/distant/crack_357.wav");
	PRECACHE_SOUND("weapons/distant/crack_556.wav");
	PRECACHE_SOUND("weapons/distant/explode3.wav");
	//PRECACHE_SOUND("weapons/distant/explode4.wav");
	PRECACHE_SOUND("weapons/distant/explode5.wav");

	g_checkExplSounds = true;
	PRECACHE_SOUND(UTIL_GetReplacementSound(NULL, "weapons/explode3.wav"));
	PRECACHE_SOUND(UTIL_GetReplacementSound(NULL, "weapons/explode4.wav"));
	PRECACHE_SOUND(UTIL_GetReplacementSound(NULL, "weapons/explode5.wav"));

	// for sevenkewp clients
	PRECACHE_GENERIC("sprites/" MOD_SPRITE_FOLDER "hud.txt");
	PRECACHE_GENERIC("sprites/" MOD_SPRITE_FOLDER "weapon_buckets.spr");
	PRECACHE_GENERIC("commandmenu_sk.txt");
	PRECACHE_GENERIC("sprites/" MOD_SPRITE_FOLDER "white.spr"); // for solid color TriAPI rendering

	if (mp_bigmap.value)
		UTIL_PrecacheLargeWorldEffects();

	//
	// Setup light animation tables. 'a' is total darkness, 'z' is maxbright.
	//
	// 0 normal
	LIGHT_STYLE(0, "m");
	LIGHT_STYLE(1, "mmnmmommommnonmmonqnmmo"); // 1 FLICKER (first variety)
	LIGHT_STYLE(2, "abcdefghijklmnopqrstuvwxyzyxwvutsrqponmlkjihgfedcba"); // 2 SLOW STRONG PULSE	
	LIGHT_STYLE(3, "mmmmmaaaaammmmmaaaaaabcdefgabcdefg"); // 3 CANDLE (first variety)
	LIGHT_STYLE(4, "mamamamamama"); // 4 FAST STROBE
	LIGHT_STYLE(5, "jklmnopqrstuvwxyzyxwvutsrqponmlkj"); // 5 GENTLE PULSE 1
	LIGHT_STYLE(6, "nmonqnmomnmomomno"); // 6 FLICKER (second variety)
	LIGHT_STYLE(7, "mmmaaaabcdefgmmmmaaaammmaamm"); // 7 CANDLE (second variety)
	LIGHT_STYLE(8, "mmmaaammmaaammmabcdefaaaammmmabcdefmmmaaaa"); // 8 CANDLE (third variety)
	LIGHT_STYLE(9, "aaaaaaaazzzzzzzz"); // 9 SLOW STROBE (fourth variety)
	LIGHT_STYLE(10, "mmamammmmammamamaaamammma"); // 10 FLUORESCENT FLICKER
	LIGHT_STYLE(11, "abcdefghijklmnopqrrqponmlkjihgfedcba"); // 11 SLOW PULSE NOT FADE TO BLACK

	// 12 UNDERWATER LIGHT MUTATION
	// this light only distorts the lightmap - no contribution
	// is made to the brightness of affected surfaces
	LIGHT_STYLE(12, "mmnnmmnnnmmnn");

	// styles 32-62 are assigned by the light program for switchable lights

	init_decals();

	// init the WorldGraph.
	WorldGraph.InitGraph();

	// make sure the .NOD file is newer than the .BSP file.
	if (!WorldGraph.CheckNODFile((char*)STRING(gpGlobals->mapname)))
	{// NOD file is not present, or is older than the BSP file.
		WorldGraph.AllocNodes();
	}
	else
	{// Load the node graph for this level
		if (!WorldGraph.FLoadGraph((char*)STRING(gpGlobals->mapname)))
		{// couldn't load, so alloc and prepare to build a graph.
			ALERT(at_console, "*Error opening .NOD file\n");
			WorldGraph.AllocNodes();
		}
		else
		{
			ALERT(at_console, "\n*Graph Loaded!\n");
		}
	}

	if (pev->speed > 0)
		CVAR_SET_FLOAT("sv_zmax", pev->speed);
	else
		CVAR_SET_FLOAT("sv_zmax", 4096);

	if (pev->netname)
	{
		ALERT(at_aiconsole, "Chapter title: %s\n", STRING(pev->netname));
		CBaseEntity* pEntity = CBaseEntity::Create("env_message", g_vecZero, g_vecZero);
		if (pEntity)
		{
			pEntity->SetThink(&CBaseEntity::SUB_CallUseToggle);
			pEntity->pev->message = pev->netname;
			pev->netname = 0;
			pEntity->pev->nextthink = gpGlobals->time + 0.3;
			pEntity->pev->spawnflags = SF_MESSAGE_ONCE;
		}
	}

	if (pev->spawnflags & SF_WORLD_DARK)
		CVAR_SET_FLOAT("v_dark", 1.0);
	else
		CVAR_SET_FLOAT("v_dark", 0.0);

	if (pev->spawnflags & SF_WORLD_TITLE)
		gDisplayTitle = TRUE;		// display the game title if this key is set
	else
		gDisplayTitle = FALSE;

	if (pev->spawnflags & SF_WORLD_FORCETEAM)
	{
		CVAR_SET_FLOAT("mp_defaultteam", 1);
	}
	else
	{
		CVAR_SET_FLOAT("mp_defaultteam", 0);
	}

	g_pGameRules->LoadMapCycle();

	const char* current_map = STRING(gpGlobals->mapname);
	mapcycle_item_t* cycleMap = g_pGameRules->GetMapCyleMap(current_map);
	mapcycle_item_t* lastCycleMap = g_pGameRules->GetMapCyleMap(g_lastMapName.c_str());

	if (cycleMap) {
		CVAR_SET_STRING("mp_nextmap", cycleMap->next->mapname);
	}
	else {
		if (g_pGameRules->mapcycle.items) {
			ALERT(at_console, "Map '%s' not in map cycle. Restarting map cycle.\n", current_map);
			CVAR_SET_STRING("mp_nextmap", g_pGameRules->mapcycle.items->mapname);
		}
		else {
			ALERT(at_console, "Map cycle empty. Clearning mp_nextmap.\n");
			CVAR_SET_STRING("mp_nextmap", "");
		}
	}

	bool newSeries = !cycleMap || !lastCycleMap || cycleMap->seriesNum != lastCycleMap->seriesNum;
	if (newSeries && current_map != g_lastMapName) {
		ALERT(at_console, "New map series started. Clearing player scores and global states\n");
		// clear saved scores if switching to map that isn't part of the same series
		g_playerScores.clear();

		// also clear global states in case the previous map series comes up again
		gGlobalState.ClearStates();
	}

	uint64_t hookStartTime = getEpochMillis();
	CALL_HOOKS_VOID(pfnMapInit);
	g_levelChangePluginTime += getEpochMillis() - hookStartTime;
}


//
// Just to ignore the "wad" field.
//
void CWorld::KeyValue(KeyValueData* pkvd)
{
	if (FStrEq(pkvd->szKeyName, "skyname"))
	{
		// Sent over net now.
		CVAR_SET_STRING("sv_skyname", pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "wad"))
	{
		// replace slashes to prevent anything being treated as an escape sequence by the engine
		// string allocator, thus breaking paths like "\valve\normandy.wad" (\\n replaced with \n)
		m_wadlist = ALLOC_STRING(replaceString(pkvd->szValue, "\\", "/").c_str());
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "sounds"))
	{
		gpGlobals->cdAudioTrack = atoi(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "WaveHeight"))
	{
		// Sent over net now.
		pev->scale = atof(pkvd->szValue) * (1.0 / 8.0);
		pkvd->fHandled = TRUE;
		CVAR_SET_FLOAT("sv_wateramp", pev->scale);
	}
	else if (FStrEq(pkvd->szKeyName, "MaxRange"))
	{
		pev->speed = atof(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "chaptertitle"))
	{
		pev->netname = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "startdark"))
	{
		// UNDONE: This is a gross hack!!! The CVAR is NOT sent over the client/sever link
		// but it will work for single player
		int flag = atoi(pkvd->szValue);
		pkvd->fHandled = TRUE;
		if (flag)
			pev->spawnflags |= SF_WORLD_DARK;
	}
	else if (FStrEq(pkvd->szKeyName, "newunit"))
	{
		// Single player only.  Clear save directory if set
		if (atoi(pkvd->szValue))
			CVAR_SET_FLOAT("sv_newunit", 1);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "gametitle"))
	{
		if (atoi(pkvd->szValue))
			pev->spawnflags |= SF_WORLD_TITLE;

		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "mapteams"))
	{
		pev->team = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "defaultteam"))
	{
		if (atoi(pkvd->szValue))
		{
			pev->spawnflags |= SF_WORLD_FORCETEAM;
		}
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "globalmodellist"))
	{
		m_globalModelList = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "globalsoundlist"))
	{
		m_globalSoundList = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "sentence_file"))
	{
		m_sentenceFile = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "materials_file"))
	{
		char temp[64];
		const char* path = UTIL_VarArgs("sound/%s/%s", STRING(gpGlobals->mapname), pkvd->szValue);
		strcpy_safe(temp, normalize_path(path).c_str(), sizeof(temp));
		m_materialsFile = ALLOC_STRING(temp);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "hud_file"))
	{
		char temp[64];
		const char* path = UTIL_VarArgs("sprites/%s", pkvd->szValue);
		strcpy_safe(temp, normalize_path(path).c_str(), sizeof(temp));
		m_hudFile = ALLOC_STRING(temp);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "skill_file"))
	{
		m_skill_file = ALLOC_STRING(UTIL_VarArgs("maps/%s", pkvd->szValue));
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "freeroam"))
	{
		m_freeRoam = atoi(pkvd->szValue) == 1;
		pkvd->fHandled = TRUE;
	}
	else
		CBaseEntity::KeyValue(pkvd);
}
