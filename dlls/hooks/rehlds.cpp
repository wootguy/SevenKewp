#include "rehlds.h"
#include "rehlds/common_rehlds.h"
#include "rehlds/maintypes.h"
#include "rehlds/public/interface.h"
#include "util.h"
#include "PluginManager.h"
#include "rehlds_util.h"
#include "TextMenu.h" // MAX_PLAYERS

#undef MAX_PACKET_ENTITIES
#include "CBasePlayer.h"

IRehldsApi* g_RehldsApi;
const RehldsFuncs_t* g_RehldsFuncs;
IRehldsServerData* g_RehldsData;
IRehldsHookchains* g_RehldsHookchains;
IRehldsServerStatic* g_RehldsSvs;

#define REHLDS_MIN_API_VERSION_MINOR 15 // the oldest that has what's needed
#define STEAM_CONFIRMED_API_VERSION_MINOR 16 // added IGameClient::IsSteamConfirmed

bool RehldsApi_Init()
{
#ifdef WIN32
	// Find the most appropriate module handle from a list of DLL candidates
	// Notes:
	// - "swds.dll" is the library Dedicated Server
	//
	//    Let's also attempt to locate the ReHLDS API in the client's library
	// - "sw.dll" is the client library for Software render, with a built-in listenserver
	// - "hw.dll" is the client library for Hardware render, with a built-in listenserver
	const char* dllNames[] = { "swds.dll", "sw.dll", "hw.dll" }; // List of DLL candidates to lookup for the ReHLDS API
	CSysModule* engineModule = NULL; // The module handle of the selected DLL
	for (const char* dllName : dllNames)
	{
		engineModule = Sys_LoadModule(dllName);
		if (engineModule)
			break; // gotcha
	}

#else
	CSysModule* engineModule = Sys_LoadModule("engine_i486.so");
#endif

	if (!engineModule)
		return false;

	CreateInterfaceFn ifaceFactory = Sys_GetFactory(engineModule);
	if (!ifaceFactory)
		return false;

	int retCode = 0;
	g_RehldsApi = (IRehldsApi*)ifaceFactory(VREHLDS_HLDS_API_VERSION, &retCode);

	if (!g_RehldsApi)
		return false;

	int majorVersion = g_RehldsApi->GetMajorVersion();
	int minorVersion = g_RehldsApi->GetMinorVersion();

	if (majorVersion != REHLDS_API_VERSION_MAJOR)
	{
		ALERT(at_error, "ReHLDS API major version mismatch; expected %d, real %d\n", REHLDS_API_VERSION_MAJOR, majorVersion);

		// need to notify that it is necessary to update the ReHLDS.
		if (majorVersion < REHLDS_API_VERSION_MAJOR)
		{
			ALERT(at_error, "Please update the ReHLDS up to a major version API >= %d\n", REHLDS_API_VERSION_MAJOR);
		}

		// need to notify that it is necessary to update the module.
		else if (majorVersion > REHLDS_API_VERSION_MAJOR)
		{
			ALERT(at_error, "Please update the mod up to a major version API >= %d\n", majorVersion);
		}

		return false;
	}

	if (minorVersion < REHLDS_MIN_API_VERSION_MINOR)
	{
		ALERT(at_error, "ReHLDS API minor version mismatch; expected at least %d, real %d\n", REHLDS_MIN_API_VERSION_MINOR, minorVersion);
		ALERT(at_error, "Please update the ReHLDS up to a minor version API >= %d\n", REHLDS_MIN_API_VERSION_MINOR);
		return false;
	}

	if (minorVersion < STEAM_CONFIRMED_API_VERSION_MINOR)
	{
		ALERT(at_error, "Update ReHLDS so that nobody can be admin before Steam confirms who they are\n");
	}

	g_RehldsFuncs = g_RehldsApi->GetFuncs();
	g_RehldsData = g_RehldsApi->GetServerData();
	g_RehldsHookchains = g_RehldsApi->GetHookchains();
	g_RehldsSvs = g_RehldsApi->GetServerStatic();

	g_engfuncs.pfnServerPrint(UTIL_VarArgs("ReHLDS API version %d.%d initialized\n",
		REHLDS_API_VERSION_MAJOR, REHLDS_API_VERSION_MINOR));

	return true;
}


bool rehlds_IsSteamConfirmed(edict_t* player) {
	if (!g_RehldsSvs || g_RehldsApi->GetMinorVersion() < STEAM_CONFIRMED_API_VERSION_MINOR) {
		return true;
	}

	IGameClient* client = g_RehldsSvs->GetClient(ENTINDEX(player) - 1);
	return !client || client->IsSteamConfirmed();
}

void rehlds_SendBigMessage_internal(int msgType, void* data, int sz, int playerindex) {
	IGameClient* dstClient = g_RehldsSvs->GetClient(playerindex - 1);
	sizebuf_t* dstDatagram = dstClient->GetDatagram();

	if (dstDatagram->cursize + sz + 3 >= dstDatagram->maxsize) {
		ALERT(at_console, "Message %s too large: %d\n", msgTypeStr(msgType), sz);
		return;
	}

	g_RehldsFuncs->MSG_WriteByte(dstDatagram, msgType);
	g_RehldsFuncs->MSG_WriteBuf(dstDatagram, sz, data);
}

// show a mute icon and return true if the listener muted the sender
bool handleMutedPlayer(int senderIdx, int listenerIdx, bool forceMute) {
	static float lastIconTime[33][33];

	if (Voice_GetClientListening(listenerIdx, senderIdx) && !forceMute) {
		return false;
	}

	// indicate that the player is muted
	if (gpGlobals->time - lastIconTime[senderIdx][listenerIdx] > 0.15f || lastIconTime[senderIdx][listenerIdx] > gpGlobals->time) {
		MESSAGE_BEGIN(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, NULL, INDEXENT(listenerIdx));
		WRITE_BYTE(TE_PLAYERATTACHMENT);
		WRITE_BYTE(senderIdx);
		WRITE_COORD(45);
		WRITE_SHORT(MODEL_INDEX(GET_MODEL("sprites/voiceicon_m.spr")));
		WRITE_SHORT(2);
		MESSAGE_END();

		lastIconTime[senderIdx][listenerIdx] = gpGlobals->time;
	}

	return true;
}

void rehlds_SendBigMessage(int msgMode, int msgType, void* data, int sz, int playerindex) {
	if (!g_RehldsFuncs) {
		ALERT(at_console, "Rehlds API not initialized!\n");
		return;
	}

	CALL_HOOKS_VOID(pfnSendBigMessage, msgMode, msgType, data, sz, playerindex);

	if (msgMode == MSG_SPEC) {
		return; // for HLTV spectators only, which the HLTV plugin records in its hook. No player gets it.
	}

	bool pluginWantsMute = false;

	if (msgMode != MSG_BROADCAST) {
		if (msgType == SVC_VOICEDATA) {
			int senderIdx = ((uint8_t*)data)[0];
			CALL_HOOKS_VOID(pfnSendVoiceData, senderIdx + 1, playerindex, ((uint8_t*)data) + 3, sz - 3, pluginWantsMute);
			if (handleMutedPlayer(senderIdx + 1, playerindex, pluginWantsMute)) {
				return;
			}
		}

		if (playerindex > 0 && playerindex <= gpGlobals->maxClients)
			rehlds_SendBigMessage_internal(msgType, data, sz, playerindex);
		return;
	}

	for (int i = 1; i <= gpGlobals->maxClients; i++) {
		CBasePlayer* plr = UTIL_PlayerByIndex(i);
		if (!plr) {
			continue;
		}

		if (msgType == SVC_VOICEDATA) {
			int senderIdx = ((uint8_t*)data)[0];
			CALL_HOOKS_VOID(pfnSendVoiceData, senderIdx + 1, playerindex, ((uint8_t*)data) + 3, sz - 3, pluginWantsMute);
			if (pluginWantsMute) {
				return;
			}

			if (handleMutedPlayer(senderIdx + 1, playerindex, pluginWantsMute)) {
				continue;
			}
		}

		rehlds_SendBigMessage_internal(msgType, data, sz, i);
	}
}

// Everyone who can hear a player is sent all of their voice data, so by sending much more than a microphone does
// they could use up other players' bandwidth, and the space for sounds and effects in their packets.
static bool IsVoiceFlood(int sender, int dataLength) {
	static cvar_t* maxRate = CVAR_GET_POINTER("sv_rehlds_voicerate"); // not in older versions of the engine
	static float spent[MAX_PLAYERS]; // bytes sent recently
	static uint64_t lastSpend[MAX_PLAYERS];

	float bytesPerSecond = maxRate ? maxRate->value : 16384;
	if (bytesPerSecond <= 0 || sender < 0 || sender >= MAX_PLAYERS)
		return false;

	uint64_t now = getEpochMillis();
	if (now > lastSpend[sender])
		spent[sender] = V_max(0.0f, spent[sender] - (now - lastSpend[sender]) * 0.001f * bytesPerSecond);
	lastSpend[sender] = now;

	float cost = dataLength + 16; // empty packets count too, because they're sent on with a header
	if (spent[sender] + cost > bytesPerSecond * 2)
		return true;

	spent[sender] += cost;
	return false;
}

void SV_ParseVoiceData_hlcoop(IGameClient* cl) {
	uint8_t chReceived[4096];
	unsigned int nDataLength = g_RehldsFuncs->MSG_ReadShort();

	if (nDataLength > sizeof(chReceived)) {
		g_RehldsFuncs->DropClient(cl, FALSE, "Invalid voice data\n");
		return;
	}

	// don't send uninitialized stack memory to clients if the packet is shorter than its claimed length
	if (g_RehldsFuncs->MSG_ReadBuf(nDataLength, chReceived) == -1) {
		g_RehldsFuncs->DropClient(cl, FALSE, "Invalid voice data\n");
		return;
	}

	if (sv_voiceenable->value == 0.0f)
		return;

	// players can't see or mute someone who hasn't spawned
	if (!cl->IsSpawned())
		return;

	int sender = cl->GetId();

	if (IsVoiceFlood(sender, nDataLength))
		return;

	CALL_HOOKS_VOID(pfnParseVoiceData, sender + 1, chReceived, nDataLength);

	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBasePlayer* plr = UTIL_PlayerByIndex(i);

		if (!plr) {
			continue;
		}

		bool pluginWantsMute = false;

		CALL_HOOKS_VOID(pfnSendVoiceData, sender + 1, i, chReceived, nDataLength, pluginWantsMute);

		if (handleMutedPlayer(sender + 1, i, pluginWantsMute)) {
			continue;
		}

		IGameClient* dstClient = g_RehldsSvs->GetClient(i - 1);
		sizebuf_t* dstDatagram = dstClient->GetDatagram();

		int nSendLength = nDataLength;
		if (sender + 1 == i && !dstClient->GetLoopback()) // voice_loopback
			nSendLength = 0;

		if (dstDatagram->cursize + nSendLength + 6 < dstDatagram->maxsize) {
			g_RehldsFuncs->MSG_WriteByte(dstDatagram, SVC_VOICEDATA);
			g_RehldsFuncs->MSG_WriteByte(dstDatagram, sender);
			g_RehldsFuncs->MSG_WriteShort(dstDatagram, nSendLength);
			g_RehldsFuncs->MSG_WriteBuf(dstDatagram, nSendLength, chReceived);
		}
	}
}

void Rehlds_HandleNetCommand(IRehldsHook_HandleNetCommand* chain, IGameClient* cl, uint8_t opcode) {
	const int clc_voicedata = 8;

	if (opcode == clc_voicedata) {
		SV_ParseVoiceData_hlcoop(cl);
		return;
	}

	chain->callNext(cl, opcode);
}

void Rehlds_SV_WriteFullClientUpdate(IRehldsHook_SV_WriteFullClientUpdate* chain,
	IGameClient* client, char* info, size_t maxlen, sizebuf_t* sb, IGameClient* receiver) {

	CALL_HOOKS_VOID(pfnUserInfo, receiver->GetEdict(), client->GetEdict(), info);

	chain->callNext(client, info, maxlen, sb, receiver);
}

void RegisterRehldsHooks() {
	if (!g_RehldsHookchains) {
		return;
	}
	g_RehldsHookchains->HandleNetCommand()->registerHook(&Rehlds_HandleNetCommand, HC_PRIORITY_DEFAULT + 1);
	g_RehldsHookchains->SV_WriteFullClientUpdate()->registerHook(&Rehlds_SV_WriteFullClientUpdate);
}

void UnregisterRehldsHooks() {
	if (!g_RehldsHookchains) {
		return;
	}
	g_RehldsHookchains->HandleNetCommand()->unregisterHook(&Rehlds_HandleNetCommand);
	g_RehldsHookchains->SV_WriteFullClientUpdate()->unregisterHook(&Rehlds_SV_WriteFullClientUpdate);
}


#include "rehlds_util.h"

void rehlds_set_perf_timings(PerfMetrics* metrics) {
	perftimings_t* timings = g_RehldsData->GetPerfTimings();

	if (timings) {
		g_perf_metrics.frame = timings->frame;
		g_perf_metrics.frameInt = timings->frameInt;
		g_perf_metrics.entityPhysics = g_perf_metrics.entityThinks < timings->physics ?
			(timings->physics - g_perf_metrics.entityThinks) : 0;
		g_perf_metrics.readPackets = timings->readPackets;
		g_perf_metrics.addToFullPack = timings->addToFullPack;
		g_perf_metrics.sendClientMessages = timings->addToFullPack < timings->sendClientMessages ?
			(timings->sendClientMessages - timings->addToFullPack) : 0;
	}
}

void rehlds_init() {
	RehldsApi_Init();
	RegisterRehldsHooks();
}

model_t* rehlds_get_model(int modelidx) {
	return g_RehldsData->GetModel(modelidx);
}