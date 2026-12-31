/***
*
*	Copyright (c) 1996-2001, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
/*

===== util.cpp ========================================================

  Utility code.  Really not optional after all.

*/
#include <cstdint>
#include "extdll.h"
#include "util.h"
#include "saverestore.h"
#include <time.h>
#include "shake.h"
#include "decals.h"
#include "CBasePlayer.h"
#include "weapons.h"
#include "gamerules.h"
#include <algorithm>
#include <fstream>
#include "user_messages.h"
#include <queue>
#include "studio.h"
#include "PluginManager.h"
#include "TextMenu.h"
#include "debug.h"
#include "hlds_hooks.h"
#include "rehlds_util.h"
#include "CBaseDMStart.h"
#include "CAmbientGeneric.h"
#include "md5.h"
#include "te_effects.h"
#include "string_deltas.h"
#include "module_funcs.h"
#include "CGameMotd.h"

#include <fstream>
#include <sys/types.h>
#include <sys/stat.h>
#include <chrono>
#include <mutex>

using namespace std::chrono;

#ifdef WIN32
#include <direct.h>
#define mkdir(path, perms) _mkdir(path)
#define stat _stat
#else
#include <unistd.h>
#include <time.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/statvfs.h>
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#include <errno.h>
#endif

static unsigned int glSeed = 0; 

unsigned int seed_table[ 256 ] =
{
	28985, 27138, 26457, 9451, 17764, 10909, 28790, 8716, 6361, 4853, 17798, 21977, 19643, 20662, 10834, 20103,
	27067, 28634, 18623, 25849, 8576, 26234, 23887, 18228, 32587, 4836, 3306, 1811, 3035, 24559, 18399, 315,
	26766, 907, 24102, 12370, 9674, 2972, 10472, 16492, 22683, 11529, 27968, 30406, 13213, 2319, 23620, 16823,
	10013, 23772, 21567, 1251, 19579, 20313, 18241, 30130, 8402, 20807, 27354, 7169, 21211, 17293, 5410, 19223,
	10255, 22480, 27388, 9946, 15628, 24389, 17308, 2370, 9530, 31683, 25927, 23567, 11694, 26397, 32602, 15031,
	18255, 17582, 1422, 28835, 23607, 12597, 20602, 10138, 5212, 1252, 10074, 23166, 19823, 31667, 5902, 24630,
	18948, 14330, 14950, 8939, 23540, 21311, 22428, 22391, 3583, 29004, 30498, 18714, 4278, 2437, 22430, 3439,
	28313, 23161, 25396, 13471, 19324, 15287, 2563, 18901, 13103, 16867, 9714, 14322, 15197, 26889, 19372, 26241,
	31925, 14640, 11497, 8941, 10056, 6451, 28656, 10737, 13874, 17356, 8281, 25937, 1661, 4850, 7448, 12744,
	21826, 5477, 10167, 16705, 26897, 8839, 30947, 27978, 27283, 24685, 32298, 3525, 12398, 28726, 9475, 10208,
	617, 13467, 22287, 2376, 6097, 26312, 2974, 9114, 21787, 28010, 4725, 15387, 3274, 10762, 31695, 17320,
	18324, 12441, 16801, 27376, 22464, 7500, 5666, 18144, 15314, 31914, 31627, 6495, 5226, 31203, 2331, 4668,
	12650, 18275, 351, 7268, 31319, 30119, 7600, 2905, 13826, 11343, 13053, 15583, 30055, 31093, 5067, 761,
	9685, 11070, 21369, 27155, 3663, 26542, 20169, 12161, 15411, 30401, 7580, 31784, 8985, 29367, 20989, 14203,
	29694, 21167, 10337, 1706, 28578, 887, 3373, 19477, 14382, 675, 7033, 15111, 26138, 12252, 30996, 21409,
	25678, 18555, 13256, 23316, 22407, 16727, 991, 9236, 5373, 29402, 6117, 15241, 27715, 19291, 19888, 19847
};

HashMap<int> g_merged_models = {
	{ "models/w_9mmar.mdl",	MERGE_MDL_W_9MMAR},
	{ "models/w_9mmarclip.mdl", MERGE_MDL_W_9MMARCLIP},
	{ "models/w_9mmclip.mdl", MERGE_MDL_W_9MMCLIP},
	{ "models/w_9mmhandgun.mdl", MERGE_MDL_W_9MMHANDGUN},
	{ "models/w_357.mdl", MERGE_MDL_W_357},
	{ "models/w_357ammobox.mdl", MERGE_MDL_W_357AMMOBOX},
	{ "models/w_argrenade.mdl", MERGE_MDL_W_ARGRENADE},
	{ "models/w_battery.mdl", MERGE_MDL_W_BATTERY},
	{ "models/w_bgrap.mdl", MERGE_MDL_W_BGRAP},
	{ "models/w_chainammo.mdl", MERGE_MDL_W_CHAINAMMO},
	{ "models/w_crossbow.mdl", MERGE_MDL_W_CROSSBOW},
	{ "models/w_crossbow_clip.mdl", MERGE_MDL_W_CROSSBOW_CLIP},
	{ "models/w_crowbar.mdl", MERGE_MDL_W_CROWBAR},
	{ "models/w_displacer.mdl", MERGE_MDL_W_DISPLACER},
	{ "models/w_egon.mdl", MERGE_MDL_W_EGON},
	{ "models/w_gauss.mdl", MERGE_MDL_W_GAUSS},
	{ "models/w_gaussammo.mdl", MERGE_MDL_W_GAUSSAMMO},
	{ "models/w_grenade.mdl", MERGE_MDL_W_GRENADE},
	{ "models/w_hgun.mdl", MERGE_MDL_W_HGUN},
	{ "models/w_longjump.mdl", MERGE_MDL_W_LONGJUMP},
	{ "models/w_medkit.mdl", MERGE_MDL_W_MEDKIT},
	{ "models/w_pipe_wrench.mdl", MERGE_MDL_W_PIPE_WRENCH},
	{ "models/w_rpg.mdl", MERGE_MDL_W_RPG},
	{ "models/w_rpgammo.mdl", MERGE_MDL_W_RPGAMMO},
	{ "models/w_satchel.mdl", MERGE_MDL_W_SATCHEL},
	{ "models/w_security.mdl", MERGE_MDL_W_SECURITY},
	{ "models/w_shotbox.mdl", MERGE_MDL_W_SHOTBOX},
	{ "models/w_shotgun.mdl", MERGE_MDL_W_SHOTGUN},
	{ "models/w_shotshell.mdl", MERGE_MDL_W_SHOTSHELL},
	{ "models/w_suit.mdl", MERGE_MDL_W_SUIT},
	{ "models/w_weaponbox.mdl", MERGE_MDL_W_WEAPONBOX},
	{ "models/grenade.mdl", MERGE_MDL_GRENADE},
	{ "models/hvr.mdl", MERGE_MDL_HVR},
	{ "models/rpgrocket.mdl", MERGE_MDL_RPGROCKET},
	{ "models/spore.mdl", MERGE_MDL_SPORE},
	{ "models/shock_effect.mdl", MERGE_MDL_SHOCK_EFFECT},
	{ "models/w_2uzis.mdl", MERGE_MDL_W_2UZIS},
	{ "models/w_uzi.mdl", MERGE_MDL_W_UZI},
	{ "models/w_uzi_clip.mdl", MERGE_MDL_W_UZI_CLIP},
	{ "models/w_saw.mdl", MERGE_MDL_W_SAW},
	{ "models/w_saw_clip.mdl", MERGE_MDL_W_SAW_CLIP},
	{ "models/w_desert_eagle.mdl", MERGE_MDL_W_DESERT_EAGLE},
	{ "models/w_m40a1.mdl", MERGE_MDL_W_M40A1},
	{ "models/w_m40a1clip.mdl", MERGE_MDL_W_M40A1_CLIP},
	{ "models/w_minigun.mdl", MERGE_MDL_W_MINIGUN},
	{ "models/w_knife.mdl", MERGE_MDL_W_KNIFE},
	{ "models/w_m16.mdl", MERGE_MDL_W_M16},
	{ "models/w_pmedkit.mdl", MERGE_MDL_W_PMEDKIT},
	{ "models/camera.mdl", MERGE_MDL_CAMERA},
};

std::string g_mp3Command;
bool g_seriesMusic; // true if music should keep playing after level change within the same series

HashMap<int> g_admins;

std::thread::id g_main_thread_id = std::this_thread::get_id();
ThreadSafeQueue<AlertMsgCall> g_thread_prints;

std::string g_lastMapName;

// maps a lower-cased file path to a replacement map
std::unordered_map<std::string, StringMap> g_replacementFiles;

MessageHistoryItem g_hudMsgHistory[MAX_TEXT_CHANNELS*33];

StringMap g_weaponRemapHL;
HashMap<SpawnFunc> g_entityRemap;

TYPEDESCRIPTION	gEntvarsDescription[] =
{
	DEFINE_ENTITY_FIELD(classname, FIELD_STRING),
	DEFINE_ENTITY_GLOBAL_FIELD(globalname, FIELD_STRING),

	DEFINE_ENTITY_FIELD(origin, FIELD_POSITION_VECTOR),
	DEFINE_ENTITY_FIELD(oldorigin, FIELD_POSITION_VECTOR),
	DEFINE_ENTITY_FIELD(velocity, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(basevelocity, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(clbasevelocity, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(movedir, FIELD_VECTOR),

	DEFINE_ENTITY_FIELD(angles, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(avelocity, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(punchangle, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(v_angle, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(endpos, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(startpos, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(impacttime, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(starttime, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(fixangle, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(idealpitch, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(pitch_speed, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(ideal_yaw, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(yaw_speed, FIELD_FLOAT),

	DEFINE_ENTITY_FIELD(modelindex, FIELD_INTEGER),
	DEFINE_ENTITY_GLOBAL_FIELD(model, FIELD_MODELNAME),

	DEFINE_ENTITY_FIELD(viewmodel, FIELD_MODELNAME),
	DEFINE_ENTITY_FIELD(weaponmodel, FIELD_MODELNAME),

	DEFINE_ENTITY_FIELD(absmin, FIELD_POSITION_VECTOR),
	DEFINE_ENTITY_FIELD(absmax, FIELD_POSITION_VECTOR),
	DEFINE_ENTITY_GLOBAL_FIELD(mins, FIELD_VECTOR),
	DEFINE_ENTITY_GLOBAL_FIELD(maxs, FIELD_VECTOR),
	DEFINE_ENTITY_GLOBAL_FIELD(size, FIELD_VECTOR),

	DEFINE_ENTITY_FIELD(ltime, FIELD_TIME),
	DEFINE_ENTITY_FIELD(nextthink, FIELD_TIME),

	DEFINE_ENTITY_FIELD(solid, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(movetype, FIELD_INTEGER),

	DEFINE_ENTITY_FIELD(skin, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(body, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(effects, FIELD_INTEGER),

	DEFINE_ENTITY_FIELD(gravity, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(friction, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(light_level, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(gaitsequence, FIELD_INTEGER),

	DEFINE_ENTITY_FIELD(frame, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(scale, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(sequence, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(animtime, FIELD_TIME),
	DEFINE_ENTITY_FIELD(framerate, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(controller, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(blending, FIELD_INTEGER),

	DEFINE_ENTITY_FIELD(rendermode, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(renderamt, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(rendercolor, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(renderfx, FIELD_INTEGER),

	DEFINE_ENTITY_FIELD(health, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(frags, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(weapons, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(takedamage, FIELD_FLOAT),

	DEFINE_ENTITY_FIELD(deadflag, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(view_ofs, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(button, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(impulse, FIELD_INTEGER),

	DEFINE_ENTITY_FIELD(chain, FIELD_EDICT),
	DEFINE_ENTITY_FIELD(dmg_inflictor, FIELD_EDICT),
	DEFINE_ENTITY_FIELD(enemy, FIELD_EDICT),
	DEFINE_ENTITY_FIELD(aiment, FIELD_EDICT),
	DEFINE_ENTITY_FIELD(owner, FIELD_EDICT),
	DEFINE_ENTITY_FIELD(groundentity, FIELD_EDICT),

	DEFINE_ENTITY_FIELD(spawnflags, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(flags, FIELD_INTEGER),

	DEFINE_ENTITY_FIELD(colormap, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(team, FIELD_INTEGER),

	DEFINE_ENTITY_FIELD(max_health, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(teleport_time, FIELD_TIME),
	DEFINE_ENTITY_FIELD(armortype, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(armorvalue, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(waterlevel, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(watertype, FIELD_INTEGER),

	// Having these fields be local to the individual levels makes it easier to test those levels individually.
	DEFINE_ENTITY_GLOBAL_FIELD(target, FIELD_STRING),
	DEFINE_ENTITY_GLOBAL_FIELD(targetname, FIELD_STRING),
	DEFINE_ENTITY_FIELD(netname, FIELD_STRING),
	DEFINE_ENTITY_FIELD(message, FIELD_STRING),

	DEFINE_ENTITY_FIELD(dmg_take, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(dmg_save, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(dmg, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(dmgtime, FIELD_TIME),

	DEFINE_ENTITY_FIELD(noise, FIELD_SOUNDNAME),
	DEFINE_ENTITY_FIELD(noise1, FIELD_SOUNDNAME),
	DEFINE_ENTITY_FIELD(noise2, FIELD_SOUNDNAME),
	DEFINE_ENTITY_FIELD(noise3, FIELD_SOUNDNAME),
	DEFINE_ENTITY_FIELD(speed, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(air_finished, FIELD_TIME),
	DEFINE_ENTITY_FIELD(pain_finished, FIELD_TIME),
	DEFINE_ENTITY_FIELD(radsuit_finished, FIELD_TIME),

	DEFINE_ENTITY_FIELD(pContainingEntity, FIELD_EDICT),
	DEFINE_ENTITY_FIELD(playerclass, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(maxspeed, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(fov, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(weaponanim, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(pushmsec, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(bInDuck, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(flTimeStepSound, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(flSwimTime, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(flDuckTime, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(iStepLeft, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(flFallVelocity, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(gamestate, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(oldbuttons, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(groupinfo, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(iuser1, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(iuser2, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(iuser3, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(iuser4, FIELD_INTEGER),
	DEFINE_ENTITY_FIELD(fuser1, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(fuser2, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(fuser3, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(fuser4, FIELD_FLOAT),
	DEFINE_ENTITY_FIELD(vuser1, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(vuser2, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(vuser3, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(vuser4, FIELD_VECTOR),
	DEFINE_ENTITY_FIELD(euser1, FIELD_EDICT),
	DEFINE_ENTITY_FIELD(euser2, FIELD_EDICT),
	DEFINE_ENTITY_FIELD(euser3, FIELD_EDICT),
	DEFINE_ENTITY_FIELD(euser4, FIELD_EDICT),
};

const int ENTVARS_COUNT = (sizeof(gEntvarsDescription) / sizeof(gEntvarsDescription[0]));

int g_groupmask = 0;
int g_groupop = 0;

unsigned int U_Random( void ) 
{ 
	glSeed *= 69069; 
	glSeed += seed_table[ glSeed & 0xff ];
 
	return ( ++glSeed & 0x0fffffff ); 
} 

void U_Srand( unsigned int seed )
{
	glSeed = seed_table[ seed & 0xff ];
}

/*
=====================
UTIL_SharedRandomLong
=====================
*/
int UTIL_SharedRandomLong( unsigned int seed, int low, int high )
{
	unsigned int range;

	U_Srand( (int)seed + low + high );

	range = high - low + 1;
	if ( !(range - 1) )
	{
		return low;
	}
	else
	{
		int offset;
		int rnum;

		rnum = U_Random();

		offset = rnum % range;

		return (low + offset);
	}
}

/*
=====================
UTIL_SharedRandomFloat
=====================
*/
float UTIL_SharedRandomFloat( unsigned int seed, float low, float high )
{
	//
	//unsigned int range;
	float range;

	U_Srand( (int)seed + *(int *)&low + *(int *)&high );

	U_Random();
	U_Random();

	range = high - low;
	if ( !range )
	{
		return low;
	}
	else
	{
		int tensixrand;
		float offset;

		tensixrand = U_Random() & 65535;

		offset = (float)tensixrand / 65536.0;

		return (low + offset * range );
	}
}

void UTIL_ParametricRocket( entvars_t *pev, Vector vecOrigin, Vector vecAngles, edict_t *owner )
{	
	pev->startpos = vecOrigin;
	// Trace out line to end pos
	TraceResult tr;
	UTIL_MakeVectors( vecAngles );
	UTIL_TraceLine( pev->startpos, pev->startpos + gpGlobals->v_forward * 8192, ignore_monsters, owner, &tr);
	pev->endpos = tr.vecEndPos;

	// Now compute how long it will take based on current velocity
	Vector vecTravel = pev->endpos - pev->startpos;
	float travelTime = 0.0;
	if ( pev->velocity.Length() > 0 )
	{
		travelTime = vecTravel.Length() / pev->velocity.Length();
	}
	pev->starttime = gpGlobals->time;
	pev->impacttime = gpGlobals->time + travelTime;
}

// Normal overrides
void UTIL_SetGroupTrace( int groupmask, int op )
{
	g_groupmask		= groupmask;
	g_groupop		= op;

	ENGINE_SETGROUPMASK( g_groupmask, g_groupop );
}

void UTIL_UnsetGroupTrace( void )
{
	g_groupmask		= 0;
	g_groupop		= 0;

	ENGINE_SETGROUPMASK( 0, 0 );
}

// Smart version, it'll clean itself up when it pops off stack
UTIL_GroupTrace::UTIL_GroupTrace( int groupmask, int op )
{
	m_oldgroupmask	= g_groupmask;
	m_oldgroupop	= g_groupop;

	g_groupmask		= groupmask;
	g_groupop		= op;

	ENGINE_SETGROUPMASK( g_groupmask, g_groupop );
}

UTIL_GroupTrace::~UTIL_GroupTrace( void )
{
	g_groupmask		=	m_oldgroupmask;
	g_groupop		=	m_oldgroupop;

	ENGINE_SETGROUPMASK( g_groupmask, g_groupop );
}

BOOL UTIL_GetNextBestWeapon( CBasePlayer *pPlayer, CBasePlayerItem *pCurrentWeapon )
{
	return g_pGameRules->GetNextBestWeapon( pPlayer, pCurrentWeapon );
}

// ripped this out of the engine
float	UTIL_AngleMod(float a)
{
	if (a < 0)
	{
		a = a + 360 * ((int)(a / 360) + 1);
	}
	else if (a >= 360)
	{
		a = a - 360 * ((int)(a / 360));
	}
	// a = (360.0/65536) * ((int)(a*(65536/360.0)) & 65535);
	return a;
}

float UTIL_AngleDiff( float destAngle, float srcAngle )
{
	float delta;

	delta = destAngle - srcAngle;
	if ( destAngle > srcAngle )
	{
		if ( delta >= 180 )
			delta -= 360;
	}
	else
	{
		if ( delta <= -180 )
			delta += 360;
	}
	return delta;
}

Vector UTIL_VecToAngles( const Vector &vec )
{
	float rgflVecOut[3];
	VEC_TO_ANGLES(vec, rgflVecOut);
	return Vector(rgflVecOut);
}

Vector UTIL_VecToSpriteAngles(const Vector& vec)
{
	float rgflVecOut[3];
	VEC_TO_ANGLES(vec, rgflVecOut);
	Vector out = Vector(rgflVecOut);
	out.x = -out.x + 180;
	out.z = 90; // TODO: this isn't enough to align with parent object angles
	return out;
}
	
//	float UTIL_MoveToOrigin( edict_t *pent, const Vector vecGoal, float flDist, int iMoveType )
void UTIL_MoveToOrigin( edict_t *pent, const Vector &vecGoal, float flDist, int iMoveType )
{
	pent->v.oldorigin = pent->v.origin; // for func_clip

	float rgfl[3];
	vecGoal.CopyToArray(rgfl);
//		return MOVE_TO_ORIGIN ( pent, rgfl, flDist, iMoveType ); 
	MOVE_TO_ORIGIN ( pent, rgfl, flDist, iMoveType ); 
}


int UTIL_EntitiesInBox( CBaseEntity **pList, int listMax, const Vector &mins, const Vector &maxs,
	int flagMask, bool ignoreDead, bool collisionOnly )
{
	edict_t		*pEdict = g_engfuncs.pfnPEntityOfEntIndex( 1 );
	CBaseEntity *pEntity;
	int			count;

	count = 0;

	if ( !pEdict )
		return count;

	for ( int i = 1; i < gpGlobals->maxEntities; i++, pEdict++ )
	{
		if ( pEdict->free )	// Not in use
			continue;
		
		if ( flagMask && !(pEdict->v.flags & flagMask) )	// Does it meet the criteria?
			continue;

		if (ignoreDead && pEdict->v.deadflag >= DEAD_DEAD)
			continue;

		Vector edMin;
		Vector edMax;
		if (collisionOnly && (pEdict->v.flags & FL_MONSTER)) {
			edMin = pEdict->v.origin + pEdict->v.mins;
			edMax = pEdict->v.origin + pEdict->v.maxs;
		}
		else {
			edMin = pEdict->v.absmin;
			edMax = pEdict->v.absmax;
		}
			
		if (mins.x > edMax.x ||
			mins.y > edMax.y ||
			mins.z > edMax.z ||
			maxs.x < edMin.x ||
			maxs.y < edMin.y ||
			maxs.z < edMin.z)
			continue;
		

		pEntity = CBaseEntity::Instance(pEdict);
		if ( !pEntity )
			continue;

		pList[ count ] = pEntity;
		count++;

		if ( count >= listMax )
			return count;
	}

	return count;
}

int UTIL_BrushEntitiesInBox(CBaseEntity** pList, int listMax, const Vector& mins, const Vector& maxs)
{
	edict_t* pEdict = g_engfuncs.pfnPEntityOfEntIndex(1);
	int			count;

	count = 0;

	if (!pEdict)
		return count;

	for (int i = 1; i < gpGlobals->maxEntities; i++, pEdict++)
	{
		if (pEdict->free)	// Not in use
			continue;

		CBaseEntity* pEntity = CBaseEntity::Instance(pEdict);
		if (!pEntity)
			continue;

		if (!strcmp("ft_hanoi", STRING(pEntity->pev->targetname))) {
			ALERT(at_console, "");
		}

		if (!pEntity->IsBSPModel()) {
			continue;
		}

		Vector edMin = pEdict->v.absmin;
		Vector edMax = pEdict->v.absmax;

		if (mins.x > edMax.x ||
			mins.y > edMax.y ||
			mins.z > edMax.z ||
			maxs.x < edMin.x ||
			maxs.y < edMin.y ||
			maxs.z < edMin.z)
			continue;

		pList[count] = pEntity;
		count++;

		if (count >= listMax)
			return count;
	}

	return count;
}


int UTIL_MonstersInSphere( CBaseEntity **pList, int listMax, const Vector &center, float radius )
{
	edict_t		*pEdict = g_engfuncs.pfnPEntityOfEntIndex( 1 );
	CBaseEntity *pEntity;
	int			count;
	float		distance, delta;

	count = 0;
	float radiusSquared = radius * radius;

	if ( !pEdict )
		return count;

	for ( int i = 1; i < gpGlobals->maxEntities; i++, pEdict++ )
	{
		if ( pEdict->free )	// Not in use
			continue;
		
		if ( !(pEdict->v.flags & (FL_CLIENT|FL_MONSTER)) )	// Not a client/monster ?
			continue;

		// Use origin for X & Y since they are centered for all monsters
		// Now X
		delta = center.x - pEdict->v.origin.x;//(pEdict->v.absmin.x + pEdict->v.absmax.x)*0.5;
		delta *= delta;

		if ( delta > radiusSquared )
			continue;
		distance = delta;
		
		// Now Y
		delta = center.y - pEdict->v.origin.y;//(pEdict->v.absmin.y + pEdict->v.absmax.y)*0.5;
		delta *= delta;

		distance += delta;
		if ( distance > radiusSquared )
			continue;

		// Now Z
		delta = center.z - (pEdict->v.absmin.z + pEdict->v.absmax.z)*0.5;
		delta *= delta;

		distance += delta;
		if ( distance > radiusSquared )
			continue;

		pEntity = CBaseEntity::Instance(pEdict);
		if ( !pEntity )
			continue;

		pList[ count ] = pEntity;
		count++;

		if ( count >= listMax )
			return count;
	}


	return count;
}


CBaseEntity *UTIL_FindEntityInSphere( CBaseEntity *pStartEntity, const Vector &vecCenter, float flRadius )
{
	edict_t	*pentEntity;

	if (pStartEntity)
		pentEntity = pStartEntity->edict();
	else
		pentEntity = NULL;

	pentEntity = FIND_ENTITY_IN_SPHERE( pentEntity, vecCenter, flRadius);

	if (!FNullEnt(pentEntity))
		return CBaseEntity::Instance(pentEntity);
	return NULL;
}

// gets byte offset in entvars_t by field name
int getEntvarsOffsetForString(const char* pszField)
{
	static HashMap<int> fieldOffsets = {
		{ "classname", offsetof(entvars_t, classname) },
		{ "model", offsetof(entvars_t, model) },
		{ "viewmodel", offsetof(entvars_t, viewmodel) },
		{ "weaponmodel", offsetof(entvars_t, weaponmodel) },
		{ "netname", offsetof(entvars_t, netname) },
		{ "target", offsetof(entvars_t, target) },
		{ "targetname", offsetof(entvars_t, targetname) },
		{ "message", offsetof(entvars_t, message) },
		{ "noise", offsetof(entvars_t, noise) },
		{ "noise1", offsetof(entvars_t, noise1) },
		{ "noise2", offsetof(entvars_t, noise2) },
		{ "noise3", offsetof(entvars_t, noise3) },
		{ "globalname", offsetof(entvars_t, globalname) },
	};

	int* val = fieldOffsets.get(pszField);

	return val ? *val : -1;
}

CBaseEntity *UTIL_FindEntityByString( CBaseEntity *pStartEntity, const char *szKeyword, const char *szValue )
{
	int iField = getEntvarsOffsetForString(szKeyword);
	if (iField == -1)
		return NULL;

	edict_t* pentEntity = NULL;
	edict_t* edicts = ENT(0);
	int startAt = pStartEntity ? pStartEntity->entindex() : 0;
	
	static char asterisk_search[256];
	const char* asterisk = strstr(szValue, "*");
	if (asterisk) {
		if (asterisk[1] == 0) {
			strcpy_safe(asterisk_search, szValue, 256);
			asterisk_search[asterisk - szValue] = 0;
		}
		else {
			// asterisk must be at the end of the string so that searches for BSP models work (*123)
			asterisk = NULL;
		}
	}

	for (int e = startAt + 1; e < gpGlobals->maxEntities; e++)
	{
		edict_t* ed = &edicts[e];
		if (ed->free)
			continue;

		const char* t = STRING(*(string_t*)((size_t)&ed->v + iField));
		if (t == 0 || t[0] == 0)
			continue;

		if (asterisk) {
			if (strstr(t, asterisk_search) == t) {
				pentEntity = ed;
				break;
			}
		}
		else {
			if (!strcmp(t, szValue)) {
				pentEntity = ed;
				break;
			}
		}
	}

	if (!FNullEnt(pentEntity))
		return CBaseEntity::Instance(pentEntity);

	return NULL;
}

CBaseEntity *UTIL_FindEntityByClassname( CBaseEntity *pStartEntity, const char *szName )
{
	return UTIL_FindEntityByString( pStartEntity, "classname", szName );
}

CBaseEntity *UTIL_FindEntityByTargetname( CBaseEntity *pStartEntity, const char *szName )
{
	return UTIL_FindEntityByString( pStartEntity, "targetname", szName );
}

CBaseEntity* UTIL_FindEntityClassByTargetname(CBaseEntity* pStartEntity, const char* szClass, const char* szName)
{
	if (!szClass || !szName) {
		return NULL;
	}

	while ((pStartEntity = UTIL_FindEntityByString(pStartEntity, "targetname", szName)) != NULL) {
		if (pStartEntity->pev->classname && !strcmp(STRING(pStartEntity->pev->classname), szClass)) {
			return pStartEntity;
		}
	}

	return NULL;
}


CBaseEntity *UTIL_FindEntityGeneric( const char *szWhatever, Vector &vecSrc, float flRadius )
{
	CBaseEntity *pEntity = NULL;

	pEntity = UTIL_FindEntityByTargetname( NULL, szWhatever );
	if (pEntity)
		return pEntity;

	CBaseEntity *pSearch = NULL;
	float flMaxDist2 = flRadius * flRadius;
	while ((pSearch = UTIL_FindEntityByClassname( pSearch, szWhatever )) != NULL)
	{
		float flDist2 = (pSearch->pev->origin - vecSrc).Length();
		flDist2 = flDist2 * flDist2;
		if (flMaxDist2 > flDist2)
		{
			pEntity = pSearch;
			flMaxDist2 = flDist2;
		}
	}
	return pEntity;
}


// returns a CBaseEntity pointer to a player by index.  Only returns if the player is spawned and connected
// otherwise returns NULL
// Index is 1 based
CBasePlayer* UTIL_PlayerByIndex( int playerIndex )
{
	if (playerIndex < 0 || playerIndex > gpGlobals->maxClients) {
		return NULL;
	}

	edict_t* pPlayerEdict = INDEXENT( playerIndex );

	return IsValidPlayer(pPlayerEdict) ? (CBasePlayer*)CBaseEntity::Instance( pPlayerEdict ) : NULL;
}

CBasePlayer* UTIL_PlayerByUserId(int userid)
{
	if (userid > 0)
	{
		for (int i = 1; i <= gpGlobals->maxClients; i++)
		{
			CBasePlayer* pPlayer = UTIL_PlayerByIndex(i);

			if (pPlayer && g_engfuncs.pfnGetPlayerUserId(pPlayer->edict()) == userid)
				return pPlayer;
		}
	}

	return NULL;
}

CBasePlayer* UTIL_PlayerBySearchString(const char* search, CBasePlayer* ignorePlayer, bool& multipleMatches)
{
	if (!search) {
		return NULL;
	}

	std::string lowerSearch = trimSpaces(toLowerCase(search));
	CBasePlayer* retPlr = NULL;
	multipleMatches = false;

	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBasePlayer* plr = UTIL_PlayerByIndex(i);
		if (!plr || plr == ignorePlayer) {
			continue;
		}
		
		std::string lowerName = toLowerCase(plr->DisplayName());
		std::string lowerId = toLowerCase(plr->GetSteamID());

		if (lowerId == lowerSearch || lowerName.find(lowerSearch) != std::string::npos) {
			if (retPlr) {
				multipleMatches = true;
				return NULL;
			}
			retPlr = plr;
		}
	}

	return retPlr;
}

CBasePlayer* UTIL_PlayerBySteamId(const char* id) {
	for (int i = 1; i <= gpGlobals->maxClients; i++) {
		CBasePlayer* pPlayer = UTIL_PlayerByIndex(i);

		if (pPlayer && !strcmp(id, pPlayer->GetSteamID())) {
			return pPlayer;
		}
	}

	return NULL;
}

CBasePlayer* UTIL_PlayerBySteamId64(uint64_t id) {
	for (int i = 1; i <= gpGlobals->maxClients; i++) {
		CBasePlayer* pPlayer = UTIL_PlayerByIndex(i);

		if (pPlayer && id == pPlayer->GetSteamID64()) {
			return pPlayer;
		}
	}

	return NULL;
}

int UTIL_CountPlayers() {
	int count = 0;

	for (int i = 1; i <= gpGlobals->maxClients; i++) {
		edict_t* plr = INDEXENT(i);

		if (plr && (plr->v.flags & (FL_CLIENT | FL_PROXY)) == FL_CLIENT && plr->v.netname && STRING(plr->v.netname)[0] != '\0') {
			count++;
		}
	}

	return count;
}

edict_t* UTIL_ClientsInPVS(edict_t* edict, int& playerCount) {
	// TODO: reimplement engine func so that it only iterates 32 edicts
	edict_t* pvsents = UTIL_EntitiesInPVS(edict);
	playerCount = 0;

	if (FNullEnt(pvsents)) {
		return pvsents;
	}

	edict_t* newList = INDEXENT(0);
	edict_t* lastPlr = newList;
	edict_t* ed = pvsents;

	// unlink edicts which aren't clients
	while (!FNullEnt(ed)) {
		if (ed->v.flags & FL_CLIENT) {
			if (FNullEnt(newList)) {
				newList = ed;
			}
			else {
				lastPlr->v.chain = ed;
			}

			lastPlr = ed;
			ed = ed->v.chain;
			playerCount++;
		}
		else {
			ed = ed->v.chain;
			lastPlr->v.chain = ed;
		}
	}
	lastPlr->v.chain = INDEXENT(0);

	return newList;
}

bool UTIL_IsClientInPVS(edict_t* edict) {
	CBaseEntity* ent = (CBaseEntity*)GET_PRIVATE(edict);
	return ent && ent->m_pvsPlayers;
}

bool IsValidPlayer(edict_t* edict) {
	return edict && !edict->free && (edict->v.flags & FL_CLIENT) && STRING(edict->v.netname)[0] != '\0';
}

void UTIL_MakeVectors( const Vector &vecAngles )
{
	MAKE_VECTORS( vecAngles );
}


void UTIL_MakeAimVectors( const Vector &vecAngles )
{
	float rgflVec[3];
	vecAngles.CopyToArray(rgflVec);
	rgflVec[0] = -rgflVec[0];
	MAKE_VECTORS(rgflVec);
}

void UTIL_MakeInvVectors( const Vector &vec, globalvars_t *pgv )
{
	MAKE_VECTORS(vec);

	pgv->v_right = pgv->v_right * -1;

	SWAP(pgv->v_forward.y, pgv->v_right.x, float);
	SWAP(pgv->v_forward.z, pgv->v_up.x, float);
	SWAP(pgv->v_right.z, pgv->v_up.y, float);
}

// copied from rehlds
void ambientsound_msg(edict_t* entity, float* pos, const char* samp, float vol, float attenuation, 
	int fFlags, int pitch, int msgDst, edict_t* dest)
{
	int soundnum;

	if (samp[0] == '!')
	{
		fFlags |= SND_SENTENCE;
		soundnum = atoi(samp + 1);
		if (soundnum >= CVOXFILESENTENCEMAX)
		{
			ALERT(at_error, "invalid sentence number: %s", &samp[1]);
			return;
		}
	}
	else
	{
		soundnum = PRECACHE_SOUND_ENT(NULL, samp);
	}

	MESSAGE_BEGIN(msgDst, SVC_SPAWNSTATICSOUND, pos, dest);
	WRITE_COORD(pos[0]);
	WRITE_COORD(pos[1]);
	WRITE_COORD(pos[2]);

	WRITE_SHORT(soundnum);
	WRITE_BYTE(vol * 255.0);
	WRITE_BYTE(attenuation * 64.0);
	WRITE_SHORT(ENTINDEX(entity));
	WRITE_BYTE(pitch);
	WRITE_BYTE(fFlags);
	MESSAGE_END();
}

void WRITE_BYTES(uint8_t* bytes, int count) {
	int longCount = count / 4;
	int byteCount = count % 4;

	int32_t* longPtr = (int32_t*)bytes;
	for (int i = 0; i < longCount; i++) {
		WRITE_LONG(*longPtr);
		longPtr++;
	}

	uint8_t* bytePtr = bytes + longCount*4;
	for (int i = 0; i < byteCount; i++) {
		WRITE_BYTE(*bytePtr);
		bytePtr++;
	}
}

void WRITE_FLOAT(float f) {
	WRITE_LONG(*(uint32_t*)&f);
}

void UTIL_EmitAmbientSound( edict_t *entity, const float* vecOrigin, const char *samp, float vol, float attenuation, int fFlags, int pitch, edict_t* dest)
{
	float rgfl[3];
	memcpy(rgfl, vecOrigin, 3 * sizeof(float));

	samp = UTIL_GetReplacementSound(entity, samp);

	char name[32];
	if (samp && *samp == '!') {
		if (SENTENCEG_Lookup(samp, name, 32) >= 0) {
			samp = name;
		}
		else {
			ALERT(at_error, "Bad sentence: %s\n", samp);
			return;
		}
	}

	if (!g_precachedSounds.get(toLowerCase(samp).c_str())) {
		// client crash if you try to play this sound
		ALERT(at_console, "EmitAmbientSound not precached: %s\n", samp);
		return;
	}

	if (dest) {
		if (UTIL_isSafeEntIndex(dest, ENTINDEX(entity), "play ambient sound")) {
			ambientsound_msg(entity, rgfl, samp, vol, attenuation, fFlags, pitch, MSG_ONE, dest);
		}
	}
	else if (ENTINDEX(entity) >= MAX_LEGACY_CLIENT_ENTS) {
		for (int i = 1; i <= gpGlobals->maxClients; i++) {
			edict_t* plr = INDEXENT(i);

			if (IsValidPlayer(plr) && UTIL_isSafeEntIndex(plr, ENTINDEX(entity), "play ambient sound")) {
				ambientsound_msg(entity, rgfl, samp, vol, attenuation, fFlags, pitch, MSG_ONE, plr);
			}
		}
	}
	else {
		EMIT_AMBIENT_SOUND(entity, rgfl, samp, vol, attenuation, fFlags, pitch);
	}
}

void UTIL_PlayGlobalMp3(const char* path, bool loop, edict_t* target) {
	// surround with ; to prevent multiple commands being joined when sent in the same frame(?)
	// this fixes music sometimes not loading/starting/stopping
	std::string mp3Path = normalize_path(UTIL_VarArgs("sound/%s", path));
	std::string mp3Command = UTIL_VarArgs("mp3 %s %s", (loop ? "loop" : "play"), mp3Path.c_str());

	MESSAGE_BEGIN(target ? MSG_ONE : MSG_ALL, SVC_STUFFTEXT, NULL, target);
	WRITE_STRING((mp3Command + "\n").c_str());
	MESSAGE_END();

	if (!target) {
		ALERT(at_console, "MP3 Command: '%s'\n", mp3Command.c_str());
		g_mp3Command = mp3Command + "\n";
		g_seriesMusic = false;
	}
}

void UTIL_StopGlobalMp3(edict_t* target) {

	MESSAGE_BEGIN(target ? MSG_ONE : MSG_ALL, SVC_STUFFTEXT, NULL, target);
	WRITE_STRING("mp3 stop\n");
	//WRITE_STRING(";cd fadeout;"); // blocked by cl_filterstuffcmd
	MESSAGE_END();

	if (!target) {
		g_mp3Command = "";
		g_seriesMusic = false;
		ALERT(at_console, "MP3 Command: 'mp3 stop'\n");
	}
}

unsigned short FixedUnsigned16( float value, float scale )
{
	int output;

	output = value * scale;
	if ( output < 0 )
		output = 0;
	if ( output > 0xFFFF )
		output = 0xFFFF;

	return (unsigned short)output;
}

short FixedSigned16( float value, float scale )
{
	int output;

	output = value * scale;

	if ( output > 32767 )
		output = 32767;

	if ( output < -32768 )
		output = -32768;

	return (short)output;
}

// Shake the screen of all clients within radius
// radius == 0, shake all clients
// UNDONE: Allow caller to shake clients not ONGROUND?
// UNDONE: Fix falloff model (disabled)?
// UNDONE: Affect user controls?
void UTIL_ScreenShake( const Vector &center, float amplitude, float frequency, float duration, float radius )
{
	int			i;
	float		localAmplitude;
	ScreenShake	shake;

	shake.duration = FixedUnsigned16( duration, 1<<12 );		// 4.12 fixed
	shake.frequency = FixedUnsigned16( frequency, 1<<8 );	// 8.8 fixed

	for ( i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *pPlayer = UTIL_PlayerByIndex( i );

		if ( !pPlayer || !(pPlayer->pev->flags & FL_ONGROUND) )	// Don't shake if not onground
			continue;

		localAmplitude = 0;

		if ( radius <= 0 )
			localAmplitude = amplitude;
		else
		{
			Vector delta = center - pPlayer->pev->origin;
			float distance = delta.Length();
	
			// Had to get rid of this falloff - it didn't work well
			if ( distance < radius )
				localAmplitude = amplitude;//radius - distance;
		}
		if ( localAmplitude )
		{
			shake.amplitude = FixedUnsigned16( localAmplitude, 1<<12 );		// 4.12 fixed
			
			MESSAGE_BEGIN( MSG_ONE, g_umsg.ScreenShake, NULL, pPlayer->edict() );		// use the magic #1 for "one client"
				
				WRITE_SHORT( shake.amplitude );				// shake amount
				WRITE_SHORT( shake.duration );				// shake lasts this long
				WRITE_SHORT( shake.frequency );				// shake noise frequency

			MESSAGE_END();
		}
	}
}

void UTIL_ScreenShake(CBasePlayer* plr, float amplitude, float frequency, float duration) {
	ScreenShake	shake;
	shake.amplitude = FixedUnsigned16(amplitude, 1 << 12);		// 4.12 fixed
	shake.duration = FixedUnsigned16(duration, 1 << 12);		// 4.12 fixed
	shake.frequency = FixedUnsigned16(frequency, 1 << 8);	// 8.8 fixed

	MESSAGE_BEGIN(MSG_ONE, g_umsg.ScreenShake, NULL, plr->edict());
	WRITE_SHORT(shake.amplitude);				// shake amount
	WRITE_SHORT(shake.duration);				// shake lasts this long
	WRITE_SHORT(shake.frequency);				// shake noise frequency
	MESSAGE_END();
}


void UTIL_ScreenShakeAll( const Vector &center, float amplitude, float frequency, float duration )
{
	UTIL_ScreenShake( center, amplitude, frequency, duration, 0 );
}


void UTIL_ScreenFadeBuild( ScreenFade &fade, const Vector &color, float fadeTime, float fadeHold, int alpha, int flags )
{
	fade.duration = FixedUnsigned16( fadeTime, 1<<12 );		// 4.12 fixed
	fade.holdTime = FixedUnsigned16( fadeHold, 1<<12 );		// 4.12 fixed
	fade.r = (int)color.x;
	fade.g = (int)color.y;
	fade.b = (int)color.z;
	fade.a = alpha;
	fade.fadeFlags = flags;
}


void UTIL_ScreenFadeWrite( const ScreenFade &fade, CBaseEntity *pEntity, bool reliable)
{
	if ( !pEntity || !pEntity->IsNetClient() )
		return;

	MESSAGE_BEGIN(reliable ? MSG_ONE : MSG_ONE_UNRELIABLE, g_umsg.ScreenFade, NULL, pEntity->edict() );		// use the magic #1 for "one client"
		
		WRITE_SHORT( fade.duration );		// fade lasts this long
		WRITE_SHORT( fade.holdTime );		// fade lasts this long
		WRITE_SHORT( fade.fadeFlags );		// fade type (in / out)
		WRITE_BYTE( fade.r );				// fade red
		WRITE_BYTE( fade.g );				// fade green
		WRITE_BYTE( fade.b );				// fade blue
		WRITE_BYTE( fade.a );				// fade blue

	MESSAGE_END();
}


void UTIL_ScreenFadeAll( const Vector &color, float fadeTime, float fadeHold, int alpha, int flags )
{
	int			i;
	ScreenFade	fade;


	UTIL_ScreenFadeBuild( fade, color, fadeTime, fadeHold, alpha, flags );

	for ( i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *pPlayer = UTIL_PlayerByIndex( i );
	
		UTIL_ScreenFadeWrite( fade, pPlayer, true );
	}
}


void UTIL_ScreenFade( CBaseEntity *pEntity, const Vector &color, float fadeTime, float fadeHold, int alpha, int flags, bool reliable )
{
	ScreenFade	fade;

	UTIL_ScreenFadeBuild( fade, color, fadeTime, fadeHold, alpha, flags );
	UTIL_ScreenFadeWrite( fade, pEntity, reliable );
}

// client crashes if lines are longer than ~80 characters
// server crashes if sending text > 511 characters
// so truncate and insert newlines to prevent that
const char* BreakupLongLines(const char* pMessage, int lineLength=79) {
	static char tmp[512];
	static char tmp2[512];

	if (strlen(pMessage) >= 512) {
		strncpy(tmp, pMessage, 511);
		tmp[511] = 0;
		pMessage = tmp;
	}

	int len = strlen(pMessage);

	if (len >= lineLength) {
		int lastNewline = 0;
		int lastSpace = 0;
		int lastSpaceIdx = 0;
		int idx = 0;

		for (int i = 0; i < len; i++) {
			if (pMessage[i] == '\n') {
				lastNewline = i;
			}
			if (pMessage[i] == ' ' || pMessage[i] == '\t') {
				lastSpace = i;
				lastSpaceIdx = idx;
			}
			if (i - lastNewline >= lineLength) {
				if (idx + 1 >= 511) {
					break;
				}

				if (i - lastSpaceIdx < V_max(1, lineLength-20)) {
					// was there a somewhat recent space? Break the line
					// and reiterate from there so that words stay intact
					i = lastSpace;
					lastNewline = i;
					idx = lastSpaceIdx;
					tmp2[idx++] = '\n';
					continue;
				}

				tmp2[idx++] = '\n';
				tmp2[idx++] = pMessage[i];
				lastNewline = i;
			}
			else {
				if (idx >= 511) {
					break;
				}
				tmp2[idx++] = pMessage[i];
			}
			tmp2[idx] = 0;
		}
		pMessage = tmp2;
	}

	return pMessage;
}

void UTIL_HudMessage( CBaseEntity *pEntity, const hudtextparms_t &textparms, const char *pMessage, int msgMode)
{
	bool isIndividual = msgMode == MSG_ONE || msgMode == MSG_ONE_UNRELIABLE;

	if (isIndividual && (!pEntity || !pEntity->IsNetClient()))
		return;

	pMessage = BreakupLongLines(pMessage);

	// 0 channel works as an alias to channel 4 which is confusing. Never allow it.
	int channel = textparms.channel ? textparms.channel : 1;

	if (channel == -1) {
		int sz = 7 * sizeof(long) + 3 + strlen(pMessage);
		uint32_t color = (textparms.r1 << 16) | (textparms.g1 << 8) | textparms.b1;

		MESSAGE_BEGIN(msgMode, SVC_DIRECTOR, NULL, pEntity ? pEntity->edict() : NULL);
		WRITE_BYTE(sz); // message size
		WRITE_BYTE(6); // director message
		WRITE_BYTE(textparms.effect); // effect
		WRITE_LONG(color); // color
		WRITE_FLOAT(textparms.x); // x
		WRITE_FLOAT(textparms.y); // y
		WRITE_FLOAT(textparms.fadeinTime); // fade in
		WRITE_FLOAT(textparms.fadeoutTime); // fade out
		WRITE_FLOAT(textparms.holdTime); // hold time
		WRITE_FLOAT(textparms.fxTime); // fx time
		WRITE_STRING(pMessage); // fx time
		MESSAGE_END();
	}
	else {
		int chan = channel % MAX_TEXT_CHANNELS;
		uint16_t y = FixedSigned16(textparms.y, 1 << 13);
		float holdTime = textparms.holdTime;

		int poffset = pEntity ? pEntity->entindex()*MAX_TEXT_CHANNELS : 0;
		MessageHistoryItem& lastMessage = g_hudMsgHistory[poffset + chan];
		float now = g_engfuncs.pfnTime();

		if (lastMessage.endTime >= now) {
			// A previous message using this channel hasn't ended yet. Sending a new message does
			// not reset the fading effects. To prevent this message from fading out too quickly,
			// the previous message's hold time must be extended. The client can update the hold
			// time of the previous message but not restart the fade timer.
			float timePassed = now - lastMessage.startTime;
			holdTime += timePassed;
			//ALERT(at_console, "Extend hold time by %f\n", timePassed);
			if (timePassed >= 255.0f) {
				ALERT(at_console, "HUD message hold time extended past 255 seconds. Text will flicker/fadeout unexpectedly.\n", holdTime);
				lastMessage.startTime = 0;
				lastMessage.endTime = 0;
			}
			else {
				//ALERT(at_console, "HUD message hold time extended to %.1f to avoid early fadeout\n", holdTime);
			}
		}
		else {
			lastMessage.startTime = now;
		}

		float fadeInDur = textparms.fadeinTime;
		if (textparms.effect == 2) {
			// fade in time is per-character in scan mode
			// This breaks the scan-in effect for extended messages, so probably best to change
			// the message channel in the map.
			fadeInDur = fadeInDur * strlen(pMessage);
		}

		lastMessage.endTime = lastMessage.startTime + fadeInDur + holdTime + textparms.fadeoutTime;

		if (!pEntity) {
			// update history for all players on this channel
			for (int i = 1; i < 33; i++) {
				g_hudMsgHistory[i * MAX_TEXT_CHANNELS + chan] = lastMessage;
			}
		}

		MESSAGE_BEGIN(msgMode, SVC_TEMPENTITY, NULL, pEntity ? pEntity->edict() : NULL);
		WRITE_BYTE(TE_TEXTMESSAGE);
		WRITE_BYTE(chan);

		WRITE_SHORT(FixedSigned16(textparms.x, 1 << 13));
		WRITE_SHORT(y);
		WRITE_BYTE(textparms.effect);

		WRITE_BYTE(textparms.r1);
		WRITE_BYTE(textparms.g1);
		WRITE_BYTE(textparms.b1);
		WRITE_BYTE(textparms.a1);

		WRITE_BYTE(textparms.r2);
		WRITE_BYTE(textparms.g2);
		WRITE_BYTE(textparms.b2);
		WRITE_BYTE(textparms.a2);

		WRITE_SHORT(FixedUnsigned16(textparms.fadeinTime, 1 << 8));
		WRITE_SHORT(FixedUnsigned16(textparms.fadeoutTime, 1 << 8));
		WRITE_SHORT(FixedUnsigned16(holdTime, 1 << 8));

		if (textparms.effect == 2)
			WRITE_SHORT(FixedUnsigned16(textparms.fxTime, 1 << 8));

		WRITE_STRING(pMessage);
		MESSAGE_END();
	}	
}

void UTIL_HudMessageAll(const hudtextparms_t& textparms, const char* pMessage, int msgMode)
{
	UTIL_HudMessage(NULL, textparms, pMessage, MSG_ALL);
}
					 
// The engine shuts down the server if a user message is bigger than 192 bytes. SayText has a byte
// before the text and a null terminator after it.
#define MAX_CHAT_PRINT_LEN 190

// Shortens a chat message that's too long to send, without splitting a UTF-8 character
static std::string LimitChatLength(const char* msg) {
	std::string text = msg;
	if (text.size() <= MAX_CHAT_PRINT_LEN) {
		return text;
	}

	bool newline = text.back() == '\n';
	size_t len = newline ? MAX_CHAT_PRINT_LEN - 1 : MAX_CHAT_PRINT_LEN;
	while (len > 0 && ((unsigned char)text[len] & 0xC0) == 0x80) {
		len--;
	}
	text.resize(len);
	if (newline) {
		text += '\n';
	}
	return text;
}

void UTIL_ClientPrintAll(PRINT_TYPE print_type, const char *msg )
{
	if (print_type == print_chat) {
		MESSAGE_BEGIN(MSG_ALL, g_umsg.SayText, NULL);
		WRITE_BYTE(0);
		WRITE_STRING(LimitChatLength(msg).c_str());
		MESSAGE_END();
	}
	else {
		for (int i = 1; i <= gpGlobals->maxClients; i++) {
			edict_t* ent = INDEXENT(i);
			if (IsValidPlayer(ent))
				CLIENT_PRINTF(ent, print_type, msg);
		}
	}
}

void UTIL_ClientPrint(CBaseEntity* client, PRINT_TYPE print_type, const char * msg)
{
	if (print_type == print_center) {
		msg = BreakupLongLines(msg, 40);
	}

	if (!client) {
		g_engfuncs.pfnServerPrint(msg);
		return;
	}
	if (!client->IsPlayer()) {
		return;
	}

	if (print_type == print_chat) {
		MESSAGE_BEGIN(MSG_ONE, g_umsg.SayText, NULL, client->edict());
		WRITE_BYTE(0);
		WRITE_STRING(LimitChatLength(msg).c_str());
		MESSAGE_END();
	}
	else {
		CLIENT_PRINTF(client->edict(), print_type, msg);
	}
}

// Players could write fake lines from other people in the chat and in the logs with new lines, or
// reverse the text around them. Control characters become spaces, and Unicode's line separators and
// text direction characters are removed.
void UTIL_CleanChatText(char* text)
{
	unsigned char* out = (unsigned char*)text;

	for (const unsigned char* in = (const unsigned char*)text; *in; in++) {
		if (*in < 0x20 || *in == 0x7f) {
			*out++ = ' ';
		}
		else if (in[0] == 0xC2 && in[1] >= 0x80 && in[1] < 0xA0) {
			*out++ = ' '; // U+0080 - U+009F
			in += 1;
		}
		else if ((in[0] == 0xE2 && in[1] == 0x80 && ((in[2] >= 0xA8 && in[2] <= 0xAE) || in[2] == 0x8E || in[2] == 0x8F)) // U+2028 - U+202E, U+200E, U+200F
			|| (in[0] == 0xE2 && in[1] == 0x81 && in[2] >= 0xA6 && in[2] <= 0xA9) // U+2066 - U+2069
			|| (in[0] == 0xD8 && in[1] == 0x9C)) { // U+061C
			in += in[0] == 0xE2 ? 2 : 1;
		}
		else {
			*out++ = *in;
		}
	}

	*out = 0;
}

void UTIL_ClientSay(CBasePlayer* plr, const char* text, const char* customPrefix, bool teamMessage,
		edict_t* target, uint32_t mutes, int customColor, const char* customName) {
	if (!plr || !text) {
		return;
	}

	if (customColor != -1 && customName) {
		plr->Rename(customName, true);
		plr->UpdateTeamInfo(customColor);
	}
	else if (plr->tempNameActive) {
		plr->Rename(plr->DisplayName(), true, plr->edict());
		plr->UpdateTeamInfo(-1, MSG_ONE, plr->edict());
	}

	std::string textTmp = text; // in case VarArgs was used to call this func
	UTIL_CleanChatText(&textTmp[0]);
	std::string prefix = "";

	if (customPrefix)
		prefix = customPrefix;
	else if (plr->IsObserver() && (teamMessage))
		prefix = UTIL_VarArgs("(SPEC) %s: ", STRING(plr->pev->netname));
	else if (teamMessage)
		prefix = UTIL_VarArgs("(TEAM) %s: ", STRING(plr->pev->netname));
	else
		prefix = UTIL_VarArgs("%s: ", STRING(plr->pev->netname));
	
	std::string msg = UTIL_VarArgs("%c%s%s\n", 2, prefix.c_str(), textTmp.c_str());

	// prevent crash from sending too large of a message
	if (msg.length() > 190) {
		msg = msg.substr(0, 190);
	}

	if (target) {
		if (!(mutes & PLRBIT(target))) {
			MESSAGE_BEGIN(MSG_ONE, g_umsg.SayText, NULL, target);
			WRITE_BYTE(plr->entindex());
			WRITE_STRING(msg.c_str());
			MESSAGE_END();
		}
	}
	else {
		for (int i = 1; i <= gpGlobals->maxClients; i++) {
			CBasePlayer* reader = UTIL_PlayerByIndex(i);
			if (!reader || (mutes & PLRBIT(reader->entindex())))
				continue;

			MESSAGE_BEGIN(MSG_ONE, g_umsg.SayText, NULL, reader->edict());
			WRITE_BYTE(plr->entindex());
			WRITE_STRING(msg.c_str());
			MESSAGE_END();
		}
	}
	if (customColor != -1 && customName) {
		plr->Rename(plr->DisplayName(), false);
		plr->UpdateTeamInfo(-1);
		// TODO: if a temp name is active, this might overflow that player from all the renaming
	}
	if (plr->tempNameActive) {
		plr->Rename(plr->m_tempName, false, plr->edict());
		plr->UpdateTeamInfo(plr->m_tempTeam, MSG_ONE, plr->edict());
	}
}

void UTIL_ClientHudConPrint(CBaseEntity* client, const hudconparms_t& params, const char* msg, bool reliable) {
	CBasePlayer* plr = client->MyPlayerPointer();
	if (!plr || !plr->IsSevenKewpClient())
		return;
	
	uint8_t msgfl = 0;

	if (params.xPercent || params.yPercent)
		msgfl |= FL_HUDCON_MSG_PERCENT;
	if (params.xEm || params.yEm)
		msgfl |= FL_HUDCON_MSG_EM;
	if (params.xPixels || params.yPixels)
		msgfl |= FL_HUDCON_MSG_PIXELS;
	if (params.attachEnt) {
		msgfl |= FL_HUDCON_MSG_ENT;
		if (params.xWorld || params.yWorld || params.zWorld)
			msgfl |= FL_HUDCON_MSG_WORLD;
	}
	if (params.flags & FL_HUDCON_WORLD)
		msgfl |= FL_HUDCON_MSG_WORLD;

	MESSAGE_BEGIN(reliable ? MSG_ONE : MSG_ONE_UNRELIABLE, g_umsg.HudConPrint, NULL, client->pev);
	
	WRITE_BYTE(msgfl);

	if (msgfl & FL_HUDCON_MSG_PERCENT) {
		WRITE_SHORT((uint16_t)clampf(params.xPercent * 65535.0f, 0, 65535));
		WRITE_SHORT((uint16_t)clampf(params.yPercent * 65535.0f, 0, 65535));
	}
	if (msgfl & FL_HUDCON_MSG_EM) {
		WRITE_SHORT((int16_t)clampf(params.xEm * 100, -32768, 32767));
		WRITE_SHORT((int16_t)clampf(params.yEm * 100, -32768, 32767));
	}
	if (msgfl & FL_HUDCON_MSG_PIXELS) {
		WRITE_SHORT(params.xPixels);
		WRITE_SHORT(params.yPixels);
	}
	if (msgfl & FL_HUDCON_MSG_WORLD) {
		WRITE_SHORT(params.xWorld);
		WRITE_SHORT(params.yWorld);
		WRITE_SHORT(params.zWorld);
	}
	if (msgfl & FL_HUDCON_MSG_ENT) {
		WRITE_SHORT(params.attachEnt);
	}

	WRITE_BYTE(params.r);
	WRITE_BYTE(params.g);
	WRITE_BYTE(params.b);
	WRITE_SHORT(params.holdTime);
	WRITE_BYTE(params.id);

	uint8_t packedFlags = (params.flags << 2) | params.alignment;
	WRITE_BYTE(packedFlags);

	WRITE_STRING(msg);

	MESSAGE_END();
}

void UTIL_ClientHudConPrintAll(const hudconparms_t& params, const char* msg, bool reliable) {
	for (int i = 1; i <= gpGlobals->maxClients; i++) {
		CBasePlayer* plr = UTIL_PlayerByIndex(i);

		if (plr)
			UTIL_ClientHudConPrint(plr, params, msg, reliable);
	}
}

void WriteHudElementParams(CBasePlayer* client, const hudelementparams_t& params, const char* sprite, bool numeric) {
	uint8_t msgfl = 0;

	uint32_t flags = params.flags;

	if (numeric)
		flags |= HUD_ELEM_IS_NUMERIC;
	else
		flags &= ~HUD_ELEM_IS_NUMERIC;

	if (params.color1.r || params.color1.g || params.color1.b)
		msgfl |= HUD_ELEM_MSG_COLOR1;
	if (params.color2.r || params.color2.g || params.color2.b)
		msgfl |= HUD_ELEM_MSG_COLOR2;
	if (params.fadeinTime || params.fadeoutTime)
		msgfl |= HUD_ELEM_MSG_FADE;
	if (params.fxTime || params.effect)
		msgfl |= HUD_ELEM_MSG_FX;
	if (params.x || params.y)
		msgfl |= HUD_ELEM_MSG_SCREEN_POS;
	if (params.xPixels || params.yPixels)
		msgfl |= HUD_ELEM_MSG_PIXEL_POS;
	
	dstring_t dstring = QueueDeltaString(ALLOC_STRING(sprite));

	WRITE_BYTE(params.channel);
	WRITE_BYTE(msgfl);
	WRITE_SHORT(flags);
	WRITE_BYTE(flags >> 16); // high byte
	WRITE_BYTE(clampi(params.holdTime * 10, 0, 255));
	WRITE_SHORT(dstring);

	if (msgfl & HUD_ELEM_MSG_SCREEN_POS) {
		WRITE_SHORT(clampf(params.x * 32767.0f, -32767.0f, 32767.0f));
		WRITE_SHORT(clampf(params.y * 32767.0f, -32767.0f, 32767.0f));
	}
	if (msgfl & HUD_ELEM_MSG_PIXEL_POS) {
		WRITE_SHORT(params.xPixels);
		WRITE_SHORT(params.yPixels);
	}
	if (msgfl & HUD_ELEM_MSG_COLOR1) {
		WRITE_BYTE(params.color1.r);
		WRITE_BYTE(params.color1.g);
		WRITE_BYTE(params.color1.b);
	}
	if (msgfl & HUD_ELEM_MSG_COLOR2) {
		WRITE_BYTE(params.color2.r);
		WRITE_BYTE(params.color2.g);
		WRITE_BYTE(params.color2.b);
	}
	if (msgfl & HUD_ELEM_MSG_FADE) {
		WRITE_BYTE(clampi(params.fadeinTime * 10, 0, 255));
		WRITE_BYTE(clampi(params.fadeoutTime * 10, 0, 255));
	}
	if (msgfl & HUD_ELEM_MSG_FX) {
		WRITE_BYTE(params.effect);
		WRITE_BYTE(clampi(params.fxTime * 10, 0, 255));
	}
}

void SendHudSpriteMessage(CBasePlayer* client, const HUDSpriteParams& hparams, const char* sprite, bool reliable) {
	uint8_t msgfl = 0;

	const hudspriteparams_t& params = hparams.spr;

	if (params.left || params.top || params.width || params.height)
		msgfl |= HUD_SPR_MSG_REGION;
	if (params.frame || params.framerate || params.numframes)
		msgfl |= HUD_SPR_MSG_ANIM;

	MESSAGE_BEGIN(reliable ? MSG_ONE : MSG_ONE_UNRELIABLE, g_umsg.HudSprite, NULL, client->pev);
	WriteHudElementParams(client, hparams.hud, sprite, false);

	WRITE_BYTE(msgfl);

	if (msgfl & HUD_SPR_MSG_ANIM) {
		WRITE_BYTE(params.frame);
		WRITE_BYTE(params.framerate);
		WRITE_BYTE(params.numframes);
	}
	if (msgfl & HUD_SPR_MSG_REGION) {
		WRITE_BYTE(params.left);
		WRITE_BYTE(params.top);
		WRITE_BYTE(params.width);
		WRITE_BYTE(params.height);
	}

	MESSAGE_END();
}

void UTIL_HudCustomSprite(CBasePlayer* client, const HUDSpriteParams& params, const char* sprite, bool reliable) {
	if (client && !client->IsSevenKewpClient())
		return;

	if (client) {
		SendHudSpriteMessage(client, params, sprite, reliable);
	}
	else {
		for (int i = 1; i <= gpGlobals->maxClients; i++) {
			CBasePlayer* plr = UTIL_PlayerByIndex(i);

			if (plr && plr->IsSevenKewpClient())
				SendHudSpriteMessage(plr, params, sprite, reliable);
		}
	}
}

void SendHudNumericMessage(CBasePlayer* client, const HUDNumDisplayParams& hparams, const char* sprite, bool reliable) {
	MESSAGE_BEGIN(reliable ? MSG_ONE : MSG_ONE_UNRELIABLE, g_umsg.HudSprite, NULL, client->pev);
	WriteHudElementParams(client, hparams.hud, sprite, true);

	const hudnumparams_t& params = hparams.num;

	WRITE_LONG(params.value);
	WRITE_BYTE(params.defdigits);
	WRITE_BYTE(params.maxdigits);

	MESSAGE_END();
}

void SendUpdateNumMessage(CBasePlayer* client, uint8_t channel, float newVal, bool reliable) {
	MESSAGE_BEGIN(reliable ? MSG_ONE : MSG_ONE_UNRELIABLE, g_umsg.HudUpdNum, NULL, client->pev);
	WRITE_BYTE(channel);
	WRITE_LONG(newVal);
	MESSAGE_END();
}

void UTIL_HudNumDisplay(CBasePlayer* client, const HUDNumDisplayParams& params, bool reliable) {
	if (client && !client->IsSevenKewpClient())
		return;

	if (client) {
		SendHudNumericMessage(client, params, "number_", reliable);
	}
	else {
		for (int i = 1; i <= gpGlobals->maxClients; i++) {
			CBasePlayer* plr = UTIL_PlayerByIndex(i);

			if (plr && plr->IsSevenKewpClient())
				SendHudNumericMessage(plr, params, "number_", reliable);
		}
	}
}

void UTIL_HudUpdateNum(CBasePlayer* client, uint8_t channel, float newVal, bool reliable) {
	if (client && !client->IsSevenKewpClient())
		return;

	if (client) {
		SendUpdateNumMessage(client, channel, newVal, reliable);
	}
	else {
		for (int i = 1; i <= gpGlobals->maxClients; i++) {
			CBasePlayer* plr = UTIL_PlayerByIndex(i);

			if (plr && plr->IsSevenKewpClient())
				SendUpdateNumMessage(plr, channel, newVal, reliable);
		}
	}
}

void UTIL_HudToggleElement(CBasePlayer* plr, uint8_t channel, bool visible) {
	if (!plr || !plr->IsSevenKewpClient())
		return;

	MESSAGE_BEGIN(MSG_ONE, g_umsg.HudSprTogl, NULL, plr->pev);
	WRITE_BYTE((channel & 0xf) | (visible << 4));
	MESSAGE_END();
}

char *UTIL_dtos1( int d )
{
	static char buf[8];
	snprintf( buf, 8, "%d", d );
	return buf;
}

char *UTIL_dtos2( int d )
{
	static char buf[8];
	snprintf( buf, 8, "%d", d );
	return buf;
}

char *UTIL_dtos3( int d )
{
	static char buf[8];
	snprintf( buf, 8, "%d", d );
	return buf;
}

char *UTIL_dtos4( int d )
{
	static char buf[8];
	snprintf( buf, 8, "%d", d );
	return buf;
}

void UTIL_ShowMessage( const char *pString, CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsNetClient() )
		return;

	MESSAGE_BEGIN( MSG_ONE, g_umsg.HudText, NULL, pEntity->edict() );
	WRITE_STRING( BreakupLongLines(pString) );
	MESSAGE_END();
}


void UTIL_ShowMessageAll( const char *pString )
{
	int		i;

	// loop through all players

	for ( i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *pPlayer = UTIL_PlayerByIndex( i );
		if ( pPlayer )
			UTIL_ShowMessage( pString, pPlayer );
	}
}

// Overloaded to add IGNORE_GLASS
void UTIL_TraceLine( const Vector &vecStart, const Vector &vecEnd, IGNORE_MONSTERS igmon, IGNORE_GLASS ignoreGlass, edict_t *pentIgnore, TraceResult *ptr )
{
	TRACE_LINE( vecStart, vecEnd, (igmon == ignore_monsters ? TRUE : FALSE) | (ignoreGlass?0x100:0), pentIgnore, ptr );
}


void UTIL_TraceLine( const Vector &vecStart, const Vector &vecEnd, IGNORE_MONSTERS igmon, edict_t *pentIgnore, TraceResult *ptr )
{
	TRACE_LINE( vecStart, vecEnd, (igmon == ignore_monsters ? TRUE : FALSE), pentIgnore, ptr );
}


void UTIL_TraceHull( const Vector &vecStart, const Vector &vecEnd, IGNORE_MONSTERS igmon, int hullNumber, edict_t *pentIgnore, TraceResult *ptr )
{
	TRACE_HULL( vecStart, vecEnd, (igmon == ignore_monsters ? TRUE : FALSE), hullNumber, pentIgnore, ptr );
}

void UTIL_TraceModel( const Vector &vecStart, const Vector &vecEnd, int hullNumber, edict_t *pentModel, TraceResult *ptr )
{
	g_engfuncs.pfnTraceModel( vecStart, vecEnd, hullNumber, pentModel, ptr );
}


TraceResult UTIL_GetGlobalTrace( )
{
	TraceResult tr;

	tr.fAllSolid		= gpGlobals->trace_allsolid;
	tr.fStartSolid		= gpGlobals->trace_startsolid;
	tr.fInOpen			= gpGlobals->trace_inopen;
	tr.fInWater			= gpGlobals->trace_inwater;
	tr.flFraction		= gpGlobals->trace_fraction;
	tr.flPlaneDist		= gpGlobals->trace_plane_dist;
	tr.pHit			= gpGlobals->trace_ent;
	tr.vecEndPos		= gpGlobals->trace_endpos;
	tr.vecPlaneNormal	= gpGlobals->trace_plane_normal;
	tr.iHitgroup		= gpGlobals->trace_hitgroup;
	return tr;
}

	
void UTIL_SetSize( entvars_t *pev, const Vector &vecMin, const Vector &vecMax )
{
	SET_SIZE( ENT(pev), vecMin, vecMax );
}
	
	
float UTIL_VecToYaw( const Vector &vec )
{
	return VEC_TO_YAW(vec);
}


void UTIL_SetOrigin( entvars_t *pev, const Vector &vecOrigin )
{
	edict_t *ent = ENT(pev);
	if ( ent )
		SET_ORIGIN( ent, vecOrigin );
}

void UTIL_ParticleEffect( const Vector &vecOrigin, const Vector &vecDirection, uint32_t ulColor, uint32_t ulCount )
{
	PARTICLE_EFFECT( vecOrigin, vecDirection, (float)ulColor, (float)ulCount );
}


float UTIL_Approach( float target, float value, float speed )
{
	float delta = target - value;

	if ( delta > speed )
		value += speed;
	else if ( delta < -speed )
		value -= speed;
	else 
		value = target;

	return value;
}


float UTIL_ApproachAngle( float target, float value, float speed )
{
	target = UTIL_AngleMod( target );
	value = UTIL_AngleMod( target );
	
	float delta = target - value;

	// Speed is assumed to be positive
	if ( speed < 0 )
		speed = -speed;

	if ( delta < -180 )
		delta += 360;
	else if ( delta > 180 )
		delta -= 360;

	if ( delta > speed )
		value += speed;
	else if ( delta < -speed )
		value -= speed;
	else 
		value = target;

	return value;
}


float UTIL_AngleDistance( float next, float cur )
{
	float delta = next - cur;

	if ( delta < -180 )
		delta += 360;
	else if ( delta > 180 )
		delta -= 360;

	return delta;
}

bool UTIL_IsValidTempEntOrigin(const Vector& v) {
	return v.x > -4096 && v.x < 4095 && v.y > -4096 && v.y < 4095 && v.z > -4096 && v.z < 4095;
}

float UTIL_SplineFraction( float value, float scale )
{
	value = scale * value;
	float valueSquared = value * value;

	// Nice little ease-in, ease-out spline-like curve
	return 3 * valueSquared - 2 * valueSquared * value;
}



Vector UTIL_GetAimVector( edict_t *pent, float flSpeed )
{
	Vector tmp;
	GET_AIM_VECTOR(pent, flSpeed, tmp);
	return tmp;
}

int UTIL_IsMasterTriggered(string_t sMaster, CBaseEntity *pActivator)
{
	if (sMaster)
	{
		CBaseEntity *pMaster = NULL;
	
		while ((pMaster = UTIL_FindEntityByTargetname(pMaster, STRING(sMaster))))
		{
			if ( pMaster && (pMaster->ObjectCaps() & FCAP_MASTER) )
				return pMaster->IsTriggered( pActivator );
		}

		ALERT(at_console, "Master was null or not a master!\n");
	}

	// if this isn't a master entity, just say yes.
	return 1;
}

BOOL UTIL_ShouldShowBlood( int color )
{
	if ( color != DONT_BLEED )
	{
		if ( color == BloodColorHuman() )
		{
			if ( CVAR_GET_FLOAT("violence_hblood") != 0 )
				return TRUE;
		}
		else
		{
			if ( CVAR_GET_FLOAT("violence_ablood") != 0 )
				return TRUE;
		}
	}
	return FALSE;
}

bool UTIL_PointInBox(const Vector& vec, Vector mins, Vector maxs) {
	return (vec.x >= mins.x && vec.x <= maxs.x) &&
		(vec.y >= mins.y && vec.y <= maxs.y) &&
		(vec.z >= mins.z && vec.z <= maxs.z);
}

Vector UTIL_RandomBloodVector( void )
{
	Vector direction;

	direction.x = RANDOM_FLOAT ( -1, 1 );
	direction.y = RANDOM_FLOAT ( -1, 1 );
	direction.z = RANDOM_FLOAT ( 0, 1 );

	return direction;
}

BOOL UTIL_TeamsMatch( const char *pTeamName1, const char *pTeamName2 )
{
	// Everyone matches unless it's teamplay
	if ( !g_pGameRules->IsTeamplay() )
		return TRUE;

	// Both on a team?
	if ( *pTeamName1 != 0 && *pTeamName2 != 0 )
	{
		if ( !stricmp( pTeamName1, pTeamName2 ) )	// Same Team?
			return TRUE;
	}

	return FALSE;
}


void UTIL_StringToVector( float *pVector, const char *pString )
{
	char *pstr, *pfront, tempString[128];
	int	j;

	strcpy_safe( tempString, pString, 128 );
	tempString[sizeof(tempString) - 1] = '\0';
	pstr = pfront = tempString;

	for ( j = 0; j < 3; j++ )			// lifted from pr_edict.c
	{
		pVector[j] = atof( pfront );

		while ( *pstr && *pstr != ' ' )
			pstr++;
		if (!*pstr)
			break;
		pstr++;
		pfront = pstr;
	}
	if (j < 2)
	{
		/*
		ALERT( at_error, "Bad field in entity!! %s:%s == \"%s\"\n",
			pkvd->szClassName, pkvd->szKeyName, pkvd->szValue );
		*/
		for (j = j+1;j < 3; j++)
			pVector[j] = 0;
	}
}

Vector UTIL_ParseVector(const char* pString) {
	Vector vec;
	UTIL_StringToVector(vec, pString);
	return vec;
}

RGB UTIL_ParseRGB(const char* pString)
{
	RGB color;
	uint8_t* pVector = (uint8_t*)&color;
	char* pstr, * pfront, tempString[128];
	int	j;

	strcpy_safe(tempString, pString, 128);
	tempString[sizeof(tempString) - 1] = '\0';
	pstr = pfront = tempString;

	for (j = 0; j < 3; j++)			// lifted from pr_edict.c
	{
		pVector[j] = atoi(pfront);

		while (*pstr && *pstr != ' ')
			pstr++;
		if (!*pstr)
			break;
		pstr++;
		pfront = pstr;
	}
	if (j < 2)
	{
		for (j = j + 1; j < 3; j++)
			pVector[j] = 0;
	}

	return color;
}

RGBA UTIL_ParseRGBA(const char* pString)
{
	RGBA color;
	uint8_t* pVector = (uint8_t*)&color;
	char* pstr, * pfront, tempString[128];
	int	j;

	strcpy_safe(tempString, pString, 128);
	tempString[sizeof(tempString) - 1] = '\0';
	pstr = pfront = tempString;

	for (j = 0; j < 4; j++)			// lifted from pr_edict.c
	{
		pVector[j] = atoi(pfront);

		while (*pstr && *pstr != ' ')
			pstr++;
		if (!*pstr)
			break;
		pstr++;
		pfront = pstr;
	}
	if (j < 2)
	{
		for (j = j + 1; j < 4; j++)
			pVector[j] = 0;
	}

	return color;
}

bool UTIL_StringIsVector(const char* pString) {
	int j;
	const char *pstr = pString;

	for (j = 0; j < 3; j++)
	{
		while (*pstr && *pstr != ' ')
			pstr++;
		if (!*pstr)
			break;
		pstr++;
	}

	return j > 2;
}

const char* UTIL_VectorToString(const Vector& v) {
	return UTIL_VarArgs("%f %f %f", v.x, v.y, v.z);
}

void UTIL_StringToIntArray( int *pVector, int count, const char *pString )
{
	char *pstr, *pfront, tempString[128];
	int	j;

	strcpy_safe( tempString, pString, 128 );
	tempString[sizeof(tempString) - 1] = '\0';
	pstr = pfront = tempString;

	for ( j = 0; j < count; j++ )			// lifted from pr_edict.c
	{
		pVector[j] = atoi( pfront );

		while ( *pstr && *pstr != ' ' )
			pstr++;
		if (!*pstr)
			break;
		pstr++;
		pfront = pstr;
	}

	for ( j++; j < count; j++ )
	{
		pVector[j] = 0;
	}
}

Vector UTIL_ClampVectorToBox( const Vector &input, const Vector &clampSize )
{
	Vector sourceVector = input;

	if ( sourceVector.x > clampSize.x )
		sourceVector.x -= clampSize.x;
	else if ( sourceVector.x < -clampSize.x )
		sourceVector.x += clampSize.x;
	else
		sourceVector.x = 0;

	if ( sourceVector.y > clampSize.y )
		sourceVector.y -= clampSize.y;
	else if ( sourceVector.y < -clampSize.y )
		sourceVector.y += clampSize.y;
	else
		sourceVector.y = 0;
	
	if ( sourceVector.z > clampSize.z )
		sourceVector.z -= clampSize.z;
	else if ( sourceVector.z < -clampSize.z )
		sourceVector.z += clampSize.z;
	else
		sourceVector.z = 0;

	return sourceVector;
}


float UTIL_WaterLevel( const Vector &position, float minz, float maxz )
{
	Vector midUp = position;
	midUp.z = minz;

	if (UTIL_PointContents(midUp) != CONTENTS_WATER)
		return minz;

	midUp.z = maxz;
	if (UTIL_PointContents(midUp) == CONTENTS_WATER)
		return maxz;

	float diff = maxz - minz;
	while (diff > 1.0)
	{
		midUp.z = minz + diff/2.0;
		if (UTIL_PointContents(midUp) == CONTENTS_WATER)
		{
			minz = midUp.z;
		}
		else
		{
			maxz = midUp.z;
		}
		diff = maxz - minz;
	}

	return midUp.z;
}

void UTIL_Remove( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return;

	pEntity->UpdateOnRemove();
	pEntity->pev->flags |= FL_KILLME;
	pEntity->pev->targetname = 0;
}

BOOL UTIL_IsValidEntity( edict_t *pent )
{
	if ( !pent || pent->free || (pent->v.flags & FL_KILLME) )
		return FALSE;
	return TRUE;
}

void UTIL_PrecacheOther( const char *szClassname, const StringMap& keys)
{
	edict_t	*pent;

	pent = CREATE_NAMED_ENTITY( MAKE_STRING( szClassname ) );
	if ( FNullEnt( pent ) )
	{
		ALERT ( at_console, UTIL_VarArgs("NULL Ent '%s' in UTIL_PrecacheOther\n", szClassname) );
		return;
	}
	
	CBaseEntity *pEntity = CBaseEntity::Instance (VARS( pent ));

	if (pEntity) {
		StringMap::iterator_t iter;
		while (keys.iterate(iter)) {
			KeyValueData dat;
			dat.fHandled = false;
			dat.szClassName = (char*)STRING(pEntity->pev->classname);
			dat.szKeyName = (char*)iter.key;
			dat.szValue = (char*)iter.value;
			DispatchKeyValue(pent, &dat);
		}

		pEntity->Precache();
	}
	REMOVE_ENTITY(pent);
}

//=========================================================
// UTIL_LogPrintf - Prints a logged message to console.
// Preceded by LOG: ( timestamp ) < message >
//=========================================================
void UTIL_LogPlayerEvent(const edict_t* plr, const char* fmt, ...)
{
	va_list			argptr;
	static char		string[1024];
	
	va_start ( argptr, fmt );
	vsnprintf ( string, 1024, fmt, argptr );
	va_end   ( argptr );

	const char* name = plr && plr->v.netname ? STRING(plr->v.netname) : "NULL";
	const char* id = plr ? GETPLAYERAUTHID(plr) : "0";

	// Print to server console
	g_engfuncs.pfnAlertMessage( at_logged, "\\%s\\%s\\ %s", name, id, string);
}

//=========================================================
// UTIL_DotPoints - returns the dot product of a line from
// src to check and vecdir.
//=========================================================
float UTIL_DotPoints ( const Vector &vecSrc, const Vector &vecCheck, const Vector &vecDir )
{
	Vector2D	vec2LOS;

	vec2LOS = ( vecCheck - vecSrc ).Make2D();
	vec2LOS = vec2LOS.Normalize();

	return DotProduct (vec2LOS , ( vecDir.Make2D() ) );
}


//=========================================================
// UTIL_StripToken - for redundant keynames
//=========================================================
void UTIL_StripToken( const char *pKey, char *pDest, int nLen)
{
	int i = 0;

	while (i < nLen - 1 && pKey[i] && pKey[i] != '#')
	{
		pDest[i] = pKey[i];
		i++;
	}
	pDest[i] = 0;
}

void UTIL_RespawnPlayer(CBasePlayer* plr, bool moveLivingPlayers, bool respawnDeadPlayers) {
	if (!plr || plr->IsObserver()) {
		return;
	}

	if (plr->IsAlive() && !moveLivingPlayers) {
		return;
	}

	// always move player entity, dead or alive
	edict_t* spawnPoint = EntSelectSpawnPoint(plr);
	if (!FNullEnt(spawnPoint)) {
		CBaseDMStart* spawn = (CBaseDMStart*)CBaseEntity::Instance(spawnPoint);
		spawn->SpawnPlayer(plr);
	}

	if (plr->IsAlive()) {
		if (respawnDeadPlayers)
			plr->pev->health = plr->pev->max_health;
	}
	else if (respawnDeadPlayers) {
		plr->Spawn();
	}
}

void UTIL_RespawnAllPlayers(bool moveLivingPlayers, bool respawnDeadPlayers) {
	for (int i = 1; i <= gpGlobals->maxClients; i++) {
		UTIL_RespawnPlayer(UTIL_PlayerByIndex(i), moveLivingPlayers, respawnDeadPlayers);
	}
}

CKeyValue GetEntvarsKeyvalue(entvars_t* pev, const char* keyName) {
	CKeyValue keyvalue = g_emptyKeyValue;

	TYPEDESCRIPTION* pField;

	for (int i = 0; i < (int)ENTVARS_COUNT; i++)
	{
		pField = &gEntvarsDescription[i];

		if (!stricmp(pField->fieldName, keyName))
		{
			keyvalue.keyName = pField->fieldName;
			keyvalue.keyOffset = pField->fieldOffset;

			switch (pField->fieldType)
			{
			case FIELD_MODELNAME:
			case FIELD_SOUNDNAME:
			case FIELD_STRING:
				keyvalue.sVal = (*(int*)((char*)pev + pField->fieldOffset));
				keyvalue.keyType = KEY_TYPE_STRING;
				break;

			case FIELD_TIME:
			case FIELD_FLOAT:
				keyvalue.fVal = (*(float*)((char*)pev + pField->fieldOffset));
				keyvalue.keyType = KEY_TYPE_FLOAT;
				break;

			case FIELD_INTEGER:
				keyvalue.iVal = (*(int*)((char*)pev + pField->fieldOffset));
				keyvalue.keyType = KEY_TYPE_INT;
				break;

			case FIELD_POSITION_VECTOR:
			case FIELD_VECTOR:
				memcpy(keyvalue.vVal, (float*)((char*)pev + pField->fieldOffset), 3 * sizeof(float));
				keyvalue.keyType = KEY_TYPE_VECTOR;
				break;

			case FIELD_EVARS: {
				entvars_t* vars = (*(entvars_t**)((char*)pev + pField->fieldOffset));
				keyvalue.sVal = vars ? vars->targetname : 0;
				keyvalue.keyType = KEY_TYPE_STRING;
				break;
			}
			case FIELD_CLASSPTR: {
				CBaseEntity* ent = (*(CBaseEntity**)((char*)pev + pField->fieldOffset));
				keyvalue.sVal = ent ? ent->pev->targetname : 0;
				keyvalue.keyType = KEY_TYPE_STRING;
				break;
			}
			case FIELD_EDICT: {
				edict_t* ent = (*(edict_t**)((char*)pev + pField->fieldOffset));
				keyvalue.sVal = ent ? ent->v.targetname : 0;
				keyvalue.keyType = KEY_TYPE_STRING;
				break;
			}
			case FIELD_ENTITY: {
				edict_t* ent = ENT((*(EOFFSET*)((char*)pev + pField->fieldOffset)));
				keyvalue.sVal = ent ? ent->v.targetname : 0;
				keyvalue.keyType = KEY_TYPE_STRING;
				break;
			}
			default:
				break;
			}
		}
	}

	return keyvalue;
}

void EntvarsKeyvalue( entvars_t *pev, KeyValueData *pkvd )
{
	int i;
	TYPEDESCRIPTION		*pField;

	for ( i = 0; i < (int)ENTVARS_COUNT; i++ )
	{
		pField = &gEntvarsDescription[i];

		if ( !stricmp( pField->fieldName, pkvd->szKeyName ) )
		{
			switch( pField->fieldType )
			{
			case FIELD_MODELNAME:
			case FIELD_SOUNDNAME:
			case FIELD_STRING:
				(*(int *)((char *)pev + pField->fieldOffset)) = ALLOC_STRING( pkvd->szValue );
				break;

			case FIELD_TIME:
			case FIELD_FLOAT:
				(*(float *)((char *)pev + pField->fieldOffset)) = atof( pkvd->szValue );
				break;

			case FIELD_INTEGER:
				(*(int *)((char *)pev + pField->fieldOffset)) = atoi( pkvd->szValue );
				break;

			case FIELD_POSITION_VECTOR:
			case FIELD_VECTOR:
				UTIL_StringToVector( (float *)((char *)pev + pField->fieldOffset), pkvd->szValue );
				break;

			default:
			case FIELD_EVARS:
			case FIELD_CLASSPTR:
			case FIELD_EDICT:
			case FIELD_ENTITY:
			case FIELD_POINTER:
				ALERT( at_error, "Bad field in entity!!\n" );
				break;
			}
			pkvd->fHandled = TRUE;
			return;
		}
	}
}

bool loadReplacementFile(const char* path, StringMap& replacements) {
	replacements.clear();

	std::string fpath = getGameFilePath(path);
	std::ifstream infile(fpath);

	if (fpath.empty() || !infile.is_open()) {
		ALERT(at_console, "Failed to load replacement file: %s\n", path);
		return false;
	}

	g_mapConfigs.put(toLowerCase(path).c_str());

	int lineNum = 0;
	std::string line;
	while (std::getline(infile, line))
	{
		lineNum++;
		std::string paths[2];

		int comments = line.find("//");
		if (comments != -1) {
			line = line.substr(0, comments);
		}

		line = trimSpaces(line);
		if (line.empty()) {
			continue;
		}

		int i = 0;
		int quotedPaths = 0;

		// sentence replacement
		if (line[0] == '!') {
			int sep = line.find_first_of(" \t");
			if (sep != -1) {
				paths[i++] = line.substr(0, sep);
				line = line.substr(sep + 1);
				quotedPaths++;
			}
		}
		
		for (; i < 2; i++) {
			int startQuote = line.find('"');
			if (startQuote == -1) {
				break;
			}

			int endQuote = line.find('"', startQuote + 1);
			if (endQuote != -1) {
				paths[i] = trimSpaces(line.substr(startQuote + 1, (endQuote - startQuote)-1));
				line = line.substr(endQuote + 1);
				quotedPaths++;
			}
			else {
				ALERT(at_warning, "%s line %d: Missing end quote\n", fpath.c_str(), lineNum);
				break;
			}
		}
		
		if (quotedPaths < 2) {
			// one or more paths is not surrounded with quotes
			// assume the paths have no spaces and just get the next X strings
			
			// in case there were an odd number of quotes
			line.erase(std::remove(line.begin(), line.end(), '"'), line.end());
			
			std::vector<std::string> parts = splitString(line, " \t");
			std::vector<std::string> nonemptyParts;
			for (int k = 0; k < (int)parts.size(); k++) {
				if (parts[k].size()) {
					nonemptyParts.push_back(parts[k]);
				}
			}

			if (quotedPaths == 0 && nonemptyParts.size() >= 2) {
				paths[0] = nonemptyParts[0];
				paths[1] = nonemptyParts[1];
			}
			else if (quotedPaths == 1 && nonemptyParts.size() >= 1) {
				paths[1] = nonemptyParts[0];
			}
			else {
				ALERT(at_warning, "%s line %d: Missing path(s)\n", fpath.c_str(), lineNum);
				continue;
			}
		}
		
		std::string p1 = paths[0][0] == '!' ? toUpperCase(paths[0]) : toLowerCase(paths[0]);
		std::string p2 = paths[1][0] == '!' ? toUpperCase(paths[1]) : toLowerCase(paths[1]);
		replacements.put(p1.c_str(), p2.c_str());
		//ALERT(at_console, "REP: %s -> %s\n", paths[0].c_str(), paths[1].c_str());
	}

	return true;
}

std::string loadReplacementFile(const char* path) {
	static char lowerPath[256];
	strcpy_safe(lowerPath, path, 256);
	for (int i = 0; lowerPath[i]; i++) {
		lowerPath[i] = tolower(lowerPath[i]);
	}

	if (g_replacementFiles.find(lowerPath) != g_replacementFiles.end()) {
		return lowerPath;
	}

	if (!loadReplacementFile(path, g_replacementFiles[lowerPath])) {
		return "";
	}

	return lowerPath;
}

void InitEdictRelocations() {
	if (!g_edictsinit) {
		// initialize all edict slots so that ents can be relocated anywhere
		// (unused slots are not marked 'free' until the total edict count requires a new slot)
		// this will hurt performance because the max edict count will always be iterated when scanning ents

		edict_t* startEdict = CREATE_ENTITY();
		int edictsToCreate = (gpGlobals->maxEntities - ENTINDEX(startEdict)) - 1;
		for (int i = 0; i < edictsToCreate; i++) {
			CREATE_ENTITY();
		}
		for (int i = 0; i <= edictsToCreate; i++) {
			REMOVE_ENTITY(startEdict + i);
		}

		g_edictsinit = 1;
		//ALERT(at_console, "Created %d edicts to prep for relocations\n", edictsToCreate);

		//PrintEntindexStats();
	}
}

void PrintEntindexStats(bool showCounts) {
	int totalFreeLowPrio = 0;
	int totalFreeNormalPrio = 0;
	int lowPrioMin = sv_max_client_edicts ? sv_max_client_edicts->value : MAX_LEGACY_CLIENT_ENTS;
	int reservedSlots = gpGlobals->maxClients + 1;

	edict_t* edicts = ENT(0);
	for (int i = reservedSlots; i < lowPrioMin; i++) {
		totalFreeNormalPrio += edicts[i].free;
	}
	for (int i = lowPrioMin; i < gpGlobals->maxEntities; i++) {
		totalFreeLowPrio += edicts[i].free;
	}

	int totalNormalSlots = lowPrioMin;
	int totalLowSlots = gpGlobals->maxEntities - lowPrioMin;
	int totalFree = totalFreeNormalPrio + totalFreeLowPrio;

	g_engfuncs.pfnServerPrint(UTIL_VarArgs("Edict stats: %d/%d TOTAL (%d/%d NORM, %d/%d LOW)\n",
		gpGlobals->maxEntities - totalFree, gpGlobals->maxEntities,
		totalNormalSlots - totalFreeNormalPrio, totalNormalSlots,
		totalLowSlots - totalFreeLowPrio, totalLowSlots));

	if (showCounts) {
		HashMap<int> normalEnts;
		int numFreeNorm = 0;

		for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities; i++) {
			CBaseEntity* ent = CBaseEntity::Instance(INDEXENT(i));

			if (FNullEnt(ent)) {
				if (i < lowPrioMin)
					numFreeNorm++;
				continue;
			}

			//if (ent->GetEntindexPriority() == ENTIDX_PRIORITY_NORMAL) {
			if (i < lowPrioMin) {
				int* val = normalEnts.get(STRING(ent->pev->classname));
				normalEnts.put(STRING(ent->pev->classname), val ? *val + 1 : 1);
			}
		}

		struct EdictStat {
			const char* name;
			int count;
		};

		std::vector<EdictStat> sortedStats;

		int totalNorm = 0;
		HashMap<int>::iterator_t it;
		while (normalEnts.iterate(it)) {
			EdictStat statz;
			statz.name = it.key;
			statz.count = *it.value;
			totalNorm += *it.value;
			sortedStats.push_back(statz);
		}

		g_engfuncs.pfnServerPrint(UTIL_VarArgs("Normal priority edicts (%d used, %d free):\n",
			totalNorm, numFreeNorm));

		std::sort(sortedStats.begin(), sortedStats.end(), [](const EdictStat& a, const EdictStat& b) {
			return a.count > b.count;
		});

		for (EdictStat& statz : sortedStats) {
			g_engfuncs.pfnServerPrint(UTIL_VarArgs("%-32s: %d\n", statz.name, statz.count));
		}
	}
}

// Moves an entity somewhere else in the edict list, based on its priority.
// Note: This will break EHANDLES, so be certain none of those are created in KeyValue
// before an entity spawns.
CBaseEntity* RelocateEntIdx(CBaseEntity* pEntity) {
	if (!mp_edictsorting.value) {
		return pEntity;
	}

	InitEdictRelocations();

	int iprio = pEntity->GetEntindexPriority();
	int eidx = pEntity->entindex();
	int bestIdx = eidx;
	edict_t* edicts = ENT(0);

	if (iprio == ENTIDX_PRIORITY_LOW) {
		// try to find a slot in the low priority area, else a normal slot, else whatever it is now
		for (int i = gpGlobals->maxEntities - 1; i >= 0; i--) {
			if (edicts[i].free) {
				bestIdx = i;
				break;
			}
		}
	}

	if (bestIdx != eidx) {
		memcpy(&edicts[bestIdx], &edicts[eidx], sizeof(edict_t));

		edicts[eidx].pvPrivateData = NULL;
		REMOVE_ENTITY(&edicts[eidx]);

		if (!g_customKeyValues.empty()) {
			g_customKeyValues[bestIdx] = g_customKeyValues[eidx];
			g_customKeyValues[eidx].clear();
		}

		pEntity->pev = &edicts[bestIdx].v;
		edicts[bestIdx].v.pContainingEntity = &edicts[bestIdx];
	}

	return pEntity;
}

void UTIL_CleanupEntities(int removeCount) {
	std::vector<CBaseMonster*> corpses;

	CBaseEntity* ent = NULL;
	while ((ent = UTIL_FindEntityByClassname(ent, "monster_*")) != NULL) {
		CBaseMonster* mon = ent->MyMonsterPointer();

		if (!mon || (!mon->IsNormalMonster() && !mon->IsPlayerCorpse()) || !mon->m_killedTime || mon->m_isFadingOut) {
			continue;
		}
		if (mon->pev->deadflag == DEAD_DYING || mon->pev->deadflag == DEAD_NO)
			continue;

		corpses.push_back(mon);
	}

	std::sort(corpses.begin(), corpses.end(), [](const CBaseMonster* a, const CBaseMonster* b) {
		return a->m_killedTime < b->m_killedTime;
	});

	removeCount = V_min((int)corpses.size(), removeCount);
	for (int i = 0; i < removeCount; i++) {
		if (corpses[i]->IsPlayerCorpse()) {
			// renderamt is used for model selection so can't fade it
			UTIL_Remove(corpses[i]);
		}
		else {
			corpses[i]->SUB_StartFadeOut();
		}
	}

	if (removeCount)
		ALERT(at_console, "Faded %d old corpses\n", removeCount);
}

edict_t* CREATE_NAMED_ENTITY(string_t cname) {
	edict_t* ed = NULL;

	if (!cname) {
		ALERT(at_error, "Tried to spawn an entity with no classname\n");
		return NULL;
	}
	
	ENTITYINIT* remap = g_entityRemap.get(STRING(cname));
	if (remap) {
		ed = CREATE_ENTITY();
		ed->v.classname = cname;
		(*remap)(&ed->v);
	}
	else {
		ed = g_engfuncs.pfnCreateNamedEntity(cname);

		if (!ed) {
			ENTITYINIT initFunc = g_pluginManager.GetCustomEntityInitFunc(STRING(cname));

			if (initFunc) {
				ed = CREATE_ENTITY();
				ed->v.classname = cname;
				initFunc(&ed->v);
			}
			else {
				ALERT(at_warning, "Invalid entity class '%s'\n", STRING(cname));
				return NULL;
			}
		}
	}

	CBaseEntity* pEntity = CBaseEntity::Instance(ed);

	return pEntity ? RelocateEntIdx(pEntity)->edict() : ed;
}

uint64_t steamid_to_steamid64(const char* steamid) {
	// The engine also has names for players without an ID (HLTV, STEAM_ID_PENDING, ...), which aren't a player's ID
	if (strlen(steamid) < 11 || strnicmp(steamid, "STEAM_", 6) || !isdigit((unsigned char)steamid[6]) || steamid[7] != ':'
		|| (steamid[8] != '0' && steamid[8] != '1') || steamid[9] != ':' || !isdigit((unsigned char)steamid[10])) {
		return 0;
	}

	uint64_t Y = atoi(steamid + 10);
	uint64_t steam64id = 76561197960265728;
	steam64id += Y * 2;

	if (steamid[8] == '1') {
		steam64id += 1;
	}

	return steam64id;
}

std::string steamid64_to_steamid(uint64_t steam64) {
	steam64 -= 76561197960265728;

	if (steam64 & 1) {
		return "STEAM_0:1:" + std::to_string((steam64 - 1) / 2);
	}

	return "STEAM_0:0:" + std::to_string(steam64 / 2);
}

bool UTIL_isSafeEntIndex(edict_t* ent, int idx, const char* action) {
	CBasePlayer* plr = UTIL_PlayerByIndex(ENTINDEX(ent));
	if (!plr) {
		return false;
	}

	int maxEdicts = plr->GetClientInfo().max_edicts;

	if (idx >= maxEdicts) {
		ALERT(at_error, "Can't %s for edict %d '%s' (max edicts for \"%s\" is %d)\n",
			action, idx, STRING(INDEXENT(idx)->v.classname), plr->DisplayName(), maxEdicts);
		plr->SendLegacyClientWarning();
		return false;
	}

	return true;
}

bool boxesIntersect(const Vector& mins1, const Vector& maxs1, const Vector& mins2, const Vector& maxs2) {
	return  (maxs1.x >= mins2.x && mins1.x <= maxs2.x) &&
		(maxs1.y >= mins2.y && mins1.y <= maxs2.y) &&
		(maxs1.z >= mins2.z && mins1.z <= maxs2.z);
}

bool fileExists(const char* path) {
	FILE* file = fopen(path, "r");
	if (file) {
		fclose(file);
		return true;
	}
	return false;
}

std::string lastMapName;

#ifdef WIN32
#include <iostream>

WORD original;
HANDLE hConsole;

void SetConsoleColor(ALERT_TYPE target) {
	if (!sv_colorcon.value)
		return;

	if (!hConsole) {
		hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
		CONSOLE_SCREEN_BUFFER_INFO info;
		GetConsoleScreenBufferInfo(hConsole, &info);
		original = info.wAttributes;
	}

	switch (target) {
	case at_error:
		SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_INTENSITY);
		break;
	case at_warning:
		SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_GREEN);
		break;
	case at_notice:
	case at_console:
		if (g_plugin_print) {
			SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
		}
		else {
			SetConsoleTextAttribute(hConsole, FOREGROUND_GREEN);
		}
		break;
	case at_aiconsole:
		SetConsoleTextAttribute(hConsole, FOREGROUND_BLUE | FOREGROUND_INTENSITY);
		break;
	case at_logged:
		SetConsoleTextAttribute(hConsole, FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
		break;
	default:
		break;
	}
	
}

void ResetConsoleColor() {
	if (!sv_colorcon.value)
		return;
	SetConsoleTextAttribute(hConsole, original);
}

#else
void SetConsoleColor(ALERT_TYPE target) {
	if (!sv_colorcon.value)
		return;

	switch (target) {
	case at_error:
		printf("\033[31m");
		break;
	case at_warning:
		printf("\033[33m");
		break;
	case at_notice:
	case at_console:
		if (g_plugin_print) {
			printf("\033[35m");
		}
		else {
			printf("\033[32m");
		}
		break;
	case at_aiconsole:
		printf("\033[94m");
		break;
	case at_logged:
		printf("\033[36m");
		break;
	default:
		break;
	}
}

void ResetConsoleColor() {
	if (!sv_colorcon.value)
		return;

	printf("\033[39m");
}
#endif

bool g_plugin_print;

void DEBUG_MSG(ALERT_TYPE target, const char* format, ...) {
	switch (target) {
	case at_console:
	case at_notice:
		if (g_developer->value < 1) {
			g_plugin_print = false;
			return;
		}
		break;
	case at_aiconsole:
		if (g_developer->value < 2) {
			g_plugin_print = false;
			return;
		}
		break;
	default:
		break;
	}

	static std::mutex m; // only allow one thread at a time to access static buffers
	std::lock_guard<std::mutex> lock(m);

	static char log_line[4096];

	va_list vl;
	va_start(vl, format);
	vsnprintf(log_line, 4096, format, vl);
	va_end(vl);

	if (std::this_thread::get_id() != g_main_thread_id) {
		g_thread_prints.enqueue({target, log_line}); // only the main thread can call engine functions
		g_plugin_print = false;
		return;
	}

	SetConsoleColor(target);

#if defined(WIN32) && (_DEBUG)
	OutputDebugString(log_line);
#endif

	g_engfuncs.pfnAlertMessage(target, "%s", log_line);

	if (g_developer->value == 0 && (target == at_error || target == at_warning)) {
		if (target == at_error) {
			g_engfuncs.pfnServerPrint("ERROR: ");
			g_engfuncs.pfnServerPrint(log_line);
		}
		else if (target == at_warning) {
			g_engfuncs.pfnServerPrint("WARNING: ");
			g_engfuncs.pfnServerPrint(log_line);
		}
	}

	ResetConsoleColor();

	if (target == at_error) {
		if (gpGlobals->mapname && lastMapName != STRING(gpGlobals->mapname)) {
			lastMapName = STRING(gpGlobals->mapname);
			writeDebugLog(g_errorFile, g_errorLogName, "error", "--- Errors for map: " + lastMapName);
		}

		std::string line = log_line;
		writeDebugLog(g_errorFile, g_errorLogName, "error", line.substr(0, line.size()-1));
		g_errorFile.flush();
	}

	g_plugin_print = false;
}

void handleThreadPrints() {
	AlertMsgCall msg;

	for (int failsafe = 0; failsafe < 128; failsafe++) {
		if (g_thread_prints.dequeue(msg)) {
			g_plugin_print = true; // so far only plugins use threads and this var isn't thread safe
			ALERT(msg.atype, "%s", msg.msg.c_str());
		}
		else {
			break;
		}
	}
}

Vector VecBModelOrigin(entvars_t* pevBModel)
{
	return pevBModel->absmin + (pevBModel->size * 0.5);
}

void PlayCDTrack(int iTrack)
{
	static const char* CdAudioTracks[30] = {
		// "cd play 0" and "cd play 1" do nothing
		"",
		"",
		"media/Half-Life01.mp3", // "cd play 2"
		"media/Prospero01.mp3",
		"media/Half-Life12.mp3",
		"media/Half-Life07.mp3",
		"media/Half-Life10.mp3",
		"media/Suspense01.mp3",
		"media/Suspense03.mp3",
		"media/Half-Life09.mp3",
		"media/Half-Life02.mp3",
		"media/Half-Life13.mp3",
		"media/Half-Life04.mp3",
		"media/Half-Life15.mp3",
		"media/Half-Life14.mp3",
		"media/Half-Life16.mp3",
		"media/Suspense02.mp3",
		"media/Half-Life03.mp3",
		"media/Half-Life08.mp3",
		"media/Prospero02.mp3",
		"media/Half-Life05.mp3",
		"media/Prospero04.mp3",
		"media/Half-Life11.mp3",
		"media/Half-Life06.mp3",
		"media/Prospero03.mp3",
		"media/Half-Life17.mp3",
		"media/Prospero05.mp3",
		"media/Suspense05.mp3",
		"media/Suspense07.mp3",
		"media/Suspense07.mp3", // "cd play 29". yes, this is valid and it's the same as 28
	};

	if (iTrack != -1 && (iTrack < 2 || iTrack > 29))
	{
		ALERT(at_warning, "TriggerCDAudio - Track %d out of range\n", iTrack);
		return;
	}

	std::string cdCommand = "";

	if (iTrack == -1)
	{
		cdCommand = "mp3 stop";
		g_mp3Command = "";
	}
	else
	{
		cdCommand = UTIL_VarArgs("mp3 play %s", CdAudioTracks[iTrack]);
		g_mp3Command = cdCommand + "\n"; // play for new joiners later
	}

	MESSAGE_BEGIN(MSG_ALL, SVC_STUFFTEXT);
	WRITE_STRING((cdCommand + "\n").c_str());
	MESSAGE_END();

	// HL behavior. Music plays through multiple levels.
	g_seriesMusic = true;

	ALERT(at_console, "CD Command: '%s'\n", cdCommand.c_str());
}

std::string sanitize_cvar_value(std::string val) {
	val = replaceString(val, ";", "");
	val.erase(std::remove(val.begin(), val.end(), '"'), val.end());
	return val;
}

const char* getActiveWeapon(entvars_t* pev) {
	CBaseEntity* ent = CBaseEntity::Instance(pev);

	if (!ent || !ent->IsPlayer()) {
		return "";
	}

	CBasePlayer* plr = (CBasePlayer*)ent;
	
	return  plr->m_pActiveItem ? STRING(plr->m_pActiveItem->pev->classname) : "";
}

void LoadAdminList(bool forceUpdate) {
	const char* ADMIN_LIST_FILE = CVAR_GET_STRING("adminlistfile");

	static uint64_t lastEditTime = 0;

	std::string fpath = getGameFilePath(ADMIN_LIST_FILE);

	if (fpath.empty()) {
		g_engfuncs.pfnServerPrint(UTIL_VarArgs("Missing admin list: '%s'\n", ADMIN_LIST_FILE));
		return;
	}

	uint64_t editTime = getFileModifiedTime(fpath.c_str());

	if (!forceUpdate && lastEditTime == editTime) {
		return; // no changes made
	}
	
	std::ifstream infile(fpath);

	if (!infile.is_open()) {
		ALERT(at_console, "Failed to open admins file: %s\n", ADMIN_LIST_FILE);
		return;
	}

	lastEditTime = editTime;

	g_admins.clear();

	std::string line;
	while (std::getline(infile, line)) {
		if (line.empty()) {
			continue;
		}

		// strip comments
		int endPos = line.find("//");
		if (endPos != -1)
			line = trimSpaces(line.substr(0, endPos));

		if (line.length() < 1) {
			continue;
		}

		int adminLevel = ADMIN_YES;

		if (line[0] == '*') {
			adminLevel = ADMIN_OWNER;
			line = line.substr(1);
		}

		g_admins.put(line.c_str(), adminLevel);
	}

	ALERT(at_console, UTIL_VarArgs("Loaded %d admin(s) from file\n", g_admins.size()));
}

int AdminLevel(CBasePlayer* plr) {
	if (!plr) {
		return ADMIN_OWNER; // probably the server console (called by command callback)
	}

	std::string steamId = (*g_engfuncs.pfnGetPlayerAuthId)(plr->edict());

	if (!IS_DEDICATED_SERVER()) {
		if (plr->entindex() == 1) {
			return ADMIN_OWNER; // listen server owner is always the first player to join (I hope)
		}
	}

	int* adminStatus = g_admins.get(steamId.c_str());
	if (adminStatus && rehlds_IsSteamConfirmed(plr->edict())) {
		return *adminStatus;
	}

	return ADMIN_NO;
}

void winPath(std::string& path) {
	for (int i = 0, size = path.size(); i < size; i++) {
		if (path[i] == '/')
			path[i] = '\\';
	}
}

std::string unwinPath(std::string path) {
	for (int i = 0, size = path.size(); i < size; i++) {
		if (path[i] == '\\')
			path[i] = '/';
	}

	return path;
}

std::vector<std::string> getDirFiles(std::string path, std::string extension, std::string startswith, bool onlyOne)
{
	std::vector<std::string> results;

#if defined(WIN32) || defined(_WIN32)
	path = path + startswith + "*." + extension;
	winPath(path);
	WIN32_FIND_DATA FindFileData;
	HANDLE hFind;

	//ALERT(at_console, "Target file is " + path);
	hFind = FindFirstFile(path.c_str(), &FindFileData);
	if (hFind == INVALID_HANDLE_VALUE)
	{
		//ALERT(at_console, "FindFirstFile failed " + str((int)GetLastError()) + " " + path);
		return results;
	}
	else
	{
		results.push_back(FindFileData.cFileName);

		while (FindNextFile(hFind, &FindFileData) != 0)
		{
			results.push_back(FindFileData.cFileName);
			if (onlyOne)
				break;
		}

		FindClose(hFind);
	}
#else
	extension = toLowerCase(extension);
	startswith = toLowerCase(startswith);
	startswith.erase(std::remove(startswith.begin(), startswith.end(), '*'), startswith.end());
	DIR* dir = opendir(path.c_str());

	if (!dir)
		return results;

	while (true)
	{
		dirent* entry = readdir(dir);

		if (!entry)
			break;

		if (entry->d_type == DT_DIR)
			continue;

		std::string name = std::string(entry->d_name);
		std::string lowerName = toLowerCase(name);

		if (extension.size() > name.size() || startswith.size() > name.size())
			continue;

		if (extension == "*" || std::equal(extension.rbegin(), extension.rend(), lowerName.rbegin()))
		{
			if (startswith.size() == 0 || std::equal(startswith.begin(), startswith.end(), lowerName.begin()))
			{
				results.push_back(name);
				if (onlyOne)
					break;
			}
		}
	}

	closedir(dir);
#endif

	return results;
}

void UTIL_FindFilesRecursive(std::string path, std::vector<std::string>& files, std::vector<std::string>& folders)
{
#if defined(WIN32) || defined(_WIN32)
	WIN32_FIND_DATAA fd;
	HANDLE hFind = FindFirstFileA((path + "\\*").c_str(), &fd);
	winPath(path);

	if (hFind == INVALID_HANDLE_VALUE)
		return;

	do
	{
		std::string name = fd.cFileName;

		if (name == "." || name == "..")
			continue;

		std::string fullPath = path + "\\" + name;

		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			folders.push_back(unwinPath(fullPath));
			UTIL_FindFilesRecursive(fullPath, files, folders);
		}
		else
		{
			files.push_back(unwinPath(fullPath));
		}

	} while (FindNextFileA(hFind, &fd));

	FindClose(hFind);
#else
	DIR* dir = opendir(path.c_str());
	if (!dir)
		return;

	struct dirent* entry;
	while ((entry = readdir(dir)) != nullptr)
	{
		std::string name = entry->d_name;

		if (name == "." || name == "..")
			continue;

		std::string fullPath = path + "/" + name;

		struct stat st;
		if (stat(fullPath.c_str(), &st) != 0)
			continue;

		if (S_ISDIR(st.st_mode))
		{
			folders.push_back(fullPath);
			UTIL_FindFilesRecursive(fullPath, files, folders);
		}
		else if (S_ISREG(st.st_mode))
		{
			files.push_back(fullPath);
		}
	}

	closedir(dir);
#endif
}

bool UTIL_DeleteFolderRecursive(std::string path) {
	std::vector<std::string> files, folders;
	UTIL_FindFilesRecursive(path, files, folders);

	bool err = false;

	for (std::string file : files) {
		if (remove(file.c_str())) {
			ALERT(at_error, "Failed to delete file %s (error %d)\n", file.c_str(), errno);
			err = true;
		}
	}

	std::sort(folders.begin(), folders.end(), [](const std::string& a, const std::string& b) {
		return std::count(a.begin(), a.end(), '/') > std::count(b.begin(), b.end(), '/');
	});

	for (std::string folder : folders) {
		if (rmdir(folder.c_str())) {
			ALERT(at_error, "Failed to delete folder %s (error %d)\n", folder.c_str(), errno);
			err = true;
		}
	}

	if (rmdir(path.c_str())) {
		ALERT(at_error, "Failed to delete folder %s (error %d)\n", path.c_str(), errno);
		err = true;
	}

	return !err;
}

void KickPlayer(edict_t* ent, const char* reason) {
	if (!ent || (ent->v.flags & FL_CLIENT) == 0) {
		return;
	}
	int userid = g_engfuncs.pfnGetPlayerUserId(ent);
	g_engfuncs.pfnServerCommand(UTIL_VarArgs("kick #%d %s\n", userid, reason));
	g_engfuncs.pfnServerExecute();
}

bool UTIL_CreateFolder(const std::string& path) {
	if (mkdir(path.c_str(), 0777) == 0) {
		return true;
	}

	return false;
}

bool UTIL_FolderExists(const std::string& path) {
	struct stat info;

	if (stat(path.c_str(), &info) != 0) {
		return false;
	}

	return (info.st_mode & S_IFDIR) != 0;
}

uint64_t getFreeSpace(const std::string& path) {
#if defined(_WIN32)
	ULARGE_INTEGER freeBytesAvailable;
	if (GetDiskFreeSpaceEx(path.c_str(), &freeBytesAvailable, NULL, NULL)) {
		return freeBytesAvailable.QuadPart;
	}
	else {
		ALERT(at_console, "Error getting free space.\n");
		return 0;
	}
#else
	struct statvfs stat;
	if (statvfs(path.c_str(), &stat) != 0) {
		ALERT(at_console, "Error getting free space.\n");
		return 0;
	}

	return (uint64_t)stat.f_bavail * (uint64_t)stat.f_bsize;
#endif
}

const char* cstr(string_t s) {
	return STRING(s);
}

int count_bits_set(uint64_t v) {
	// https://graphics.stanford.edu/~seander/bithacks.html
	int c; // c accumulates the total bits set in v

	for (c = 0; v; c++) {
		v &= v - 1; // clear the least significant bit set
	}

	return c;
}

void UTIL_ForceRetouch(edict_t* ent) {
	// hack to call SV_LinkEdict(ent, TRUE) in the engine, which calls Touch on all touched triggers
	Vector oldOrigin = ent->v.origin;
	edict_t* oldGround = ent->v.groundentity;
	int oldFlags = ent->v.flags;
	ent->v.flags |= FL_FLY | FL_PARTIALGROUND;

	WALK_MOVE(ent, 0, 0, WALKMOVE_WORLDONLY);

	ent->v.flags = oldFlags;
	ent->v.groundentity = oldGround;
	ent->v.origin = oldOrigin;
	UTIL_SetOrigin(&ent->v, ent->v.origin);
}

const char* UTIL_GetReplacementSound(edict_t* ent, const char* sound) {
	std::string lowerSound = toLowerCase(sound);
	const char* lsound = lowerSound.c_str();

	CBaseEntity* base = CBaseEntity::Instance(ent);

	if (base && base->m_soundReplacementPath) {
		StringMap& soundReplacements =
			g_replacementFiles[STRING(base->m_soundReplacementPath)];

		const char* replacement = soundReplacements.get(lsound);

		if (replacement) {
			return replacement;
		}
	}
	
	const char* globalReplacement = g_soundReplacements.get(lsound);
	if (globalReplacement) {
		return globalReplacement;
	}

	return sound;
}

const char* UTIL_GetReplacementModel(const char* model) {
	std::string lowerMdl = toLowerCase(model);

	const char* globalReplacement = g_soundReplacements.get(lowerMdl.c_str());
	if (globalReplacement) {
		return globalReplacement;
	}

	return model;
}

// multiply a matrix with a vector (assumes w component of vector is 1.0f) 
Vector matMultVector(const std::vector<float>& rotMat, const Vector& v)
{
	Vector outv;
	outv.x = rotMat[0] * v.x + rotMat[4] * v.y + rotMat[8] * v.z + rotMat[12];
	outv.y = rotMat[1] * v.x + rotMat[5] * v.y + rotMat[9] * v.z + rotMat[13];
	outv.z = rotMat[2] * v.x + rotMat[6] * v.y + rotMat[10] * v.z + rotMat[14];
	return outv;
}

std::vector<float> rotationMatrix(Vector axis, float angle)
{
	axis = axis.Normalize();
	float s = sin(angle);
	float c = cos(angle);
	float oc = 1.0 - c;

	return {
		oc * axis.x * axis.x + c,          oc * axis.x * axis.y - axis.z * s, oc * axis.z * axis.x + axis.y * s, 0.0,
		oc * axis.x * axis.y + axis.z * s, oc * axis.y * axis.y + c,          oc * axis.y * axis.z - axis.x * s, 0.0,
		oc * axis.z * axis.x - axis.y * s, oc * axis.y * axis.z + axis.x * s, oc * axis.z * axis.z + c,			 0.0,
		0.0,                               0.0,                               0.0,								 1.0
	};
}

Vector UTIL_RotatePoint(Vector pos, Vector angles)
{
	Vector yawAxis = Vector(0, 0, 1);
	Vector pitAxis = Vector(0, 1, 0);
	Vector rollAxis = Vector(1, 0, 0);

	const float toRadians = M_PI / 180.0f;

	std::vector<float> yawRotMat = rotationMatrix(yawAxis,angles.y * toRadians);
	pitAxis = matMultVector(yawRotMat, pitAxis);
	rollAxis = matMultVector(yawRotMat, rollAxis);

	std::vector<float> pitRotMat = rotationMatrix(pitAxis, angles.x * toRadians);
	rollAxis = matMultVector(pitRotMat, rollAxis);

	std::vector<float> rollRotMat = rotationMatrix(rollAxis, angles.z * toRadians);

	pos = matMultVector(yawRotMat, pos);
	pos = matMultVector(pitRotMat, pos);
	pos = matMultVector(rollRotMat, pos);

	return pos;
}

// Given a point that has been rotated around 0,0,0 by "angles", figure out
// where the point would be if we were to unapply all of those rotations.
Vector UTIL_UnwindPoint(Vector pos, Vector angles)
{
	const float toRadians = M_PI / 180.0f;

	Vector yawAxis = Vector(0, 0, 1);
	Vector pitAxis = Vector(0, 1, 0);
	Vector rollAxis = Vector(1, 0, 0);
	angles.x = angles.x * toRadians;
	angles.y = angles.y * toRadians;
	angles.z = angles.z * toRadians;

	// get rotation axes from angles
	std::vector<float> yawRotMat = rotationMatrix(yawAxis, angles.y);
	pitAxis = matMultVector(yawRotMat, pitAxis);
	rollAxis = matMultVector(yawRotMat, rollAxis);
	std::vector<float> pitRotMat = rotationMatrix(pitAxis, angles.x);
	rollAxis = matMultVector(pitRotMat, rollAxis);

	// create matrices that undo the rotations
	yawRotMat = rotationMatrix(yawAxis, -angles.y);
	pitRotMat = rotationMatrix(pitAxis, -angles.x);
	std::vector<float> rollRotMat = rotationMatrix(rollAxis, -angles.z);

	// apply opposite rotations in reverse order
	pos = matMultVector(rollRotMat, pos);
	pos = matMultVector(pitRotMat, pos);
	pos = matMultVector(yawRotMat, pos);

	/*
	angles.x *= -toRadians;
	angles.y *= -toRadians;
	angles.z *= -toRadians;

	// Compute rotation matrices (negated angles)
	std::vector<float> rollRotMat = rotationMatrix(Vector(0, 0, 1), angles.z);
	std::vector<float> pitchRotMat = rotationMatrix(Vector(1, 0, 0), angles.x);
	std::vector<float> yawRotMat = rotationMatrix(Vector(0, 1, 0), angles.y);

	// Apply rotations in **reverse order** (undoing the original transform)
	pos = matMultVector(yawRotMat, pos);
	pos = matMultVector(pitchRotMat, pos);
	pos = matMultVector(rollRotMat, pos);
	*/
	return pos;
}


void UTIL_ResetVoiceChannel(CBasePlayer* plr) {
	if (!plr)
		return;

	// TODO: this doesn't always work. Rapidly toggle thirdperson around a player using mic and
	// it should start stuttering. The distance you are from the player affects stuttering.
	// You can slowly walk back and forth over an invisible boundary to fix/break the mic audio.
	/*
	for (int i = 1; i <= gpGlobals->maxClients; i++) {
		CBasePlayer* otherp = UTIL_PlayerByIndex(i);

		if (otherp) {
			uint16_t dat = (otherp->entindex() << 3) | CHAN_NETWORKVOICE_BASE;
			MESSAGE_BEGIN(MSG_ONE, SVC_STOPSOUND, NULL, plr->edict());
			WRITE_SHORT(dat);
			MESSAGE_END();
		}
	}
	*/

	MESSAGE_BEGIN(MSG_ONE, SVC_STUFFTEXT, NULL, plr->edict());
	WRITE_STRING("stopsound\n");
	MESSAGE_END();

	plr->m_initSoundTime = gpGlobals->time + 0.1f; // restart ambient sounds
}

void UTIL_MD5HashData(uint8_t digest[16], uint8_t* data, int dataLen) {
	MD5Context mdc;
	MD5Init(&mdc);
	MD5Update(&mdc, data, dataLen);
	MD5Final(digest, &mdc);
}

void UTIL_MD5HashFile(uint8_t digest[16], const char* fpath) {
	int len;
	unsigned char* data = LOAD_FILE_FOR_ME(fpath, &len);
	if (!data) {
		ALERT(at_console, "Hash file failed to load '%s'\n", fpath);
		return;
	}
	UTIL_MD5HashData(digest, data, len);
	FREE_FILE(data);
}

void UTIL_SendUserInfo_hooked(edict_t* msgPlayer, edict_t* infoPlayer, char* info) {
	CALL_HOOKS_VOID(pfnUserInfo, msgPlayer, infoPlayer, info);
	UTIL_SendUserInfo(msgPlayer, infoPlayer, info);
}

// Removes the keys that start with an underscore. They're for the server only, like the _pw that players
// set for AMX Mod X, and the engine doesn't send them to other players either.
static std::string RemovePrivateUserInfo(const char* info) {
	std::string out;

	while (*info) {
		const char* key = *info == '\\' ? info + 1 : info;
		const char* value = strchr(key, '\\');
		const char* end = value ? strchr(value + 1, '\\') : NULL;
		if (!end) {
			end = info + strlen(info);
		}
		if (*key != '_') {
			out.append(info, end - info);
		}
		info = end;
	}

	return out;
}

void UTIL_SendUserInfo(edict_t* msgPlayer, edict_t* infoPlayer, char* info) {
	std::string publicInfo = RemovePrivateUserInfo(info);

	MESSAGE_BEGIN(MSG_ONE, SVC_UPDATEUSERINFO, 0, msgPlayer);
	WRITE_BYTE(ENTINDEX(infoPlayer) - 1);
	WRITE_LONG(0); // client user id (???)
	WRITE_STRING(publicInfo.c_str());
	for (int i = 0; i < 16; i++) {
		WRITE_BYTE(0x00); // CD Key hash (???)
	}
	MESSAGE_END();
}

float UTIL_RayBoxIntersect(Vector start, Vector rayDir, Vector mins, Vector maxs) {
	/*
	Fast Ray-Box Intersection
	by Andrew Woo
	from "Graphics Gems", Academic Press, 1990
	https://web.archive.org/web/20090803054252/http://tog.acm.org/resources/GraphicsGems/gems/RayBox.c
	*/

	bool inside = true;
	char quadrant[3];
	int i;
	int whichPlane;
	double maxT[3];
	double candidatePlane[3];

	float* origin = (float*)&start;
	float* dir = (float*)&rayDir;
	float* minB = (float*)&mins;
	float* maxB = (float*)&maxs;
	float coord[3];

	const char RIGHT = 0;
	const char LEFT = 1;
	const char MIDDLE = 2;

	/* Find candidate planes; this loop can be avoided if
	rays cast all from the eye(assume perpsective view) */
	for (i = 0; i < 3; i++) {
		if (origin[i] < minB[i]) {
			quadrant[i] = LEFT;
			candidatePlane[i] = minB[i];
			inside = false;
		}
		else if (origin[i] > maxB[i]) {
			quadrant[i] = RIGHT;
			candidatePlane[i] = maxB[i];
			inside = false;
		}
		else {
			quadrant[i] = MIDDLE;
		}
	}

	/* Ray origin inside bounding box */
	if (inside) {
		return 0;
	}

	/* Calculate T distances to candidate planes */
	for (i = 0; i < 3; i++) {
		if (quadrant[i] != MIDDLE && dir[i] != 0.0f)
			maxT[i] = (candidatePlane[i] - origin[i]) / dir[i];
		else
			maxT[i] = -1.0f;
	}

	/* Get largest of the maxT's for final choice of intersection */
	whichPlane = 0;
	for (i = 1; i < 3; i++) {
		if (maxT[whichPlane] < maxT[i])
			whichPlane = i;
	}

	/* Check final candidate actually inside box */
	if (maxT[whichPlane] < 0.0f)
		return -1;
	for (i = 0; i < 3; i++) {
		if (whichPlane != i) {
			coord[i] = origin[i] + maxT[whichPlane] * dir[i];
			if (coord[i] < minB[i] || coord[i] > maxB[i])
				return -1;
		}
		else {
			coord[i] = candidatePlane[i];
		}
	}
	/* ray hits box */

	Vector intersectPoint(coord[0], coord[1], coord[2]);
	return (intersectPoint - start).Length();
}

uint32_t UTIL_ClientBitMask(int clientMod) {
	uint32_t bits = 0;

	for (int i = 1; i <= gpGlobals->maxClients; i++) {
		CBasePlayer* plr = UTIL_PlayerByIndex(i);

		if (plr && plr->m_clientModVersion == clientMod) {
			bits |= PLRBIT(plr->edict());
		}
	}

	return bits;
}

bool UTIL_MapReplacesModel(const char* fpath) {
	std::string lowerPath = toLowerCase(fpath);
	fpath = lowerPath.c_str();

	const char* mapReplacement = g_modelReplacements.get(fpath);
	const char* modReplacement = g_modelReplacementsMod.get(fpath);
	if (!mapReplacement) mapReplacement = "";
	if (!modReplacement) modReplacement = "";

	// only precache the model if the model is replaced with something
	// the mod doesn't already replace it with.
	return strcmp(mapReplacement, modReplacement);
}

bool UTIL_TestPVS(Vector viewPos, edict_t* target) {
	unsigned char* pvs = ENGINE_SET_PVS((float*)&viewPos);
	return ENGINE_CHECK_VISIBILITY(target, pvs);
}

bool UTIL_TestPAS(Vector viewPos, edict_t* target) {
	unsigned char* pas = ENGINE_SET_PAS((float*)&viewPos);
	return ENGINE_CHECK_VISIBILITY(target, pas);
}

void UTIL_SendPredictionCvars(CBasePlayer* target) {
	// prediction related cvars
	for (int i = 1; i <= gpGlobals->maxClients; i++) {
		CBasePlayer* plr = UTIL_PlayerByIndex(i);

		if (!plr || (target && target != plr) || !plr->IsSevenKewpClient())
			continue;

		MESSAGE_BEGIN(MSG_ONE, g_umsg.PredCvars, NULL, plr->pev);
		WRITE_BYTE(soundvariety.value);
		WRITE_BYTE(mp_flashlight_size.value);
		MESSAGE_END();
	}
}

void UTIL_SyncPredictionCvars() {
	static float oldSoundVariety;
	static float oldFlashlightSize;

	if (oldSoundVariety != soundvariety.value || oldFlashlightSize != mp_flashlight_size.value) {
		UTIL_SendPredictionCvars(NULL);
	}

	oldSoundVariety = soundvariety.value;
	oldFlashlightSize = mp_flashlight_size.value;
}

void UTIL_UpdateWeaponState(CBasePlayer* plr, int state, int wepId, int clip) {
	if (clip > 127 && plr->IsSevenKewpClient()) {
		uint16_t ammoVal = V_max(0, clip);

		// show the client that ammo is being spent, if exceeding max renderable ammo
		if (clip > 999) {
			ammoVal = 990 + (clip % 10);
		}

		MESSAGE_BEGIN(MSG_ONE, g_umsg.CurWeaponX, NULL, plr->pev);
		WRITE_BYTE(state);
		WRITE_BYTE(wepId);
		WRITE_SHORT(ammoVal);
		MESSAGE_END();
	}
	else {
		MESSAGE_BEGIN(MSG_ONE, g_umsg.CurWeapon, NULL, plr->pev);
		WRITE_BYTE(state);
		WRITE_BYTE(wepId);
		WRITE_BYTE(clip);
		MESSAGE_END();
	}
}

HMODULE GetServerModule() {
	static HMODULE thisModule = NULL;

	if (thisModule)
		return thisModule;

#ifdef WIN32
	GetModuleHandleEx(
		GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
		GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		(LPCTSTR)&GetServerModule,
		&thisModule
	);
#else
	Dl_info info{};

	if (!dladdr((void*)&GetServerModule, &info))
		return nullptr;

	thisModule = dlopen(info.dli_fname, RTLD_NOW | RTLD_NOLOAD);
#endif

	return thisModule;
}

SpawnFunc UTIL_GetEntitySpawnFunc(const char* classname, GetEntitySpawnFuncSearchMode searchMode) {
	if (!classname || !classname[0])
		return NULL;

	// this is a mapper-facing util, and it's possible to use maliciously. Do some basic validation
	// so nobody calls "WindowsDeleteSystem32" or whatever dangerous export I'm unaware of.
	static StringSet valid_default_cnames = {
		"aiscripted_sequence", "custom_precache", "gibshooter", "global_light_control",
		"infodecal", "monstermaker", "multi_manager", "multisource",
		"op4mortar", "speaker", "squadmaker", "target_cdaudio", "weaponbox",
		"world_items", "light", "cycler"
	};

	static const char* valid_prefixes[] = {
		"ambient_", "ammo_", "cycler_", "env_",
		"game_", "info_", "item_", "light_",
		"monster_", "path_", "player_", "scripted_",
		"trigger_", "weapon_", "xen_"
	};

	bool isValidExport = valid_default_cnames.hasKey(classname);

	for (int i = 0; !isValidExport && i < ARRAY_SZ(valid_prefixes); i++) {
		if (strstr(classname, valid_prefixes[i]) == classname) {
			isValidExport = true;
		}
	}

	if (!isValidExport) {
		ALERT(at_error, "Can't load DLL func for '%s'. Entity classes must use standard prefixes like \"weapon_\" or \"monster_\".\n", classname);
		return NULL;
	}

	if (searchMode != SPAWNFUNC_SEARCH_MOD_ONLY) {
		SpawnFunc initFunc = g_pluginManager.GetCustomEntityInitFunc(classname);
		if (initFunc) {
			return initFunc;
		}
	}

	if (searchMode != SPAWNFUNC_SEARCH_PLUGINS_ONLY) {
		HMODULE thisModule = GetServerModule();
		return (SpawnFunc)GetProcAddress(thisModule, classname);
	}

	return NULL;
}

Vector UTIL_RandomPointOnSphere() {
	float z = 2.0f * RANDOM_FLOAT(0, 1) - 1.0f;
	float theta = 2.0f * (float)M_PI * RANDOM_FLOAT(0, 1);
	float r = sqrtf(1.0f - z * z);

	return Vector(r * cosf(theta), r * sinf(theta), z);
}

uint8_t BloodColorHuman() {
	return mp_blood_color_human.value;
}

uint8_t BloodColorAlien() {
	return mp_blood_color_alien.value;
}

void UTIL_SendMotd(CBasePlayer* plr, const char* text) {
	if (!plr)
		return;

	const int chunk_size = 60;
	int char_count = 0;
	const char* pText = text;

	while (pText && *pText && char_count < MAX_MOTD_LENGTH)
	{
		static char chunk[chunk_size + 1];
		strcpy_safe(chunk, pText, chunk_size+1);

		char_count += strlen(chunk);
		if (char_count < MAX_MOTD_LENGTH)
			pText = text + char_count;
		else
			pText = NULL;

		MESSAGE_BEGIN(MSG_ONE, g_umsg.MOTD, NULL, plr->edict());
		WRITE_BYTE(pText && *pText ? FALSE : TRUE);	// FALSE means there is still more message to come
		WRITE_STRING(chunk);
		MESSAGE_END();
	}
}

int UTIL_SendMotdFromFile(CBasePlayer* plr, const char* title, const char* fpath) {
	int sz;
	char* motd_data = (char*)UTIL_LoadFile(fpath, &sz);
	if (!motd_data) {
		return -1;
	}

	static char buffer[MAX_MOTD_LENGTH];
	strcpy_safe(buffer, motd_data, V_min(sz+1, MAX_MOTD_LENGTH));
	delete[] motd_data;

	MESSAGE_BEGIN(MSG_ONE, g_umsg.ServerName, NULL, plr->edict());
	WRITE_STRING(title);
	MESSAGE_END();

	UTIL_SendMotd(plr, buffer);

	MESSAGE_BEGIN(MSG_ONE, g_umsg.ServerName, NULL, plr->edict());
	WRITE_STRING(CVAR_GET_STRING("hostname"));
	MESSAGE_END();

	return sz;
}

int getProcessPriority() {
#ifdef _WIN32
	switch (GetPriorityClass(GetCurrentProcess())) {
	case IDLE_PRIORITY_CLASS: return THREAD_PRIORITY_LOWEST;
	case BELOW_NORMAL_PRIORITY_CLASS: return THREAD_PRIORITY_BELOW_NORMAL;
	case NORMAL_PRIORITY_CLASS: return THREAD_PRIORITY_NORMAL;
	case ABOVE_NORMAL_PRIORITY_CLASS: return THREAD_PRIORITY_ABOVE_NORMAL;
	case HIGH_PRIORITY_CLASS: return THREAD_PRIORITY_HIGHEST;
	case REALTIME_PRIORITY_CLASS: return THREAD_PRIORITY_HIGHEST;
	default:
		return THREAD_PRIORITY_NORMAL;
	}
#else
	errno = 0;
	int priority = getpriority(PRIO_PROCESS, 0);

	if (priority == -1 && errno != 0)
		return -1;

	return priority;
#endif
}

// For windows this is a single step in priority.
// For linux this is 5 "nice" steps for higher, 10 steps for lower
int adjustPriority(int priority, int steps) {
	if (steps == 0)
		return priority;

#ifdef _WIN32
	const int total_steps = 5;
	int win_prio_steps[total_steps] = {
		THREAD_PRIORITY_LOWEST,
		THREAD_PRIORITY_BELOW_NORMAL,
		THREAD_PRIORITY_NORMAL,
		THREAD_PRIORITY_ABOVE_NORMAL,
		THREAD_PRIORITY_HIGHEST,
	};

	int cur_step = -1;
	for (int i = 0; i < total_steps; i++) {
		if (priority == win_prio_steps[i]) {
			cur_step = i;
			break;
		}
	}

	if (cur_step == -1) {
		ALERT(at_error, "Unknown process priority %d. Can't adjust.\n", priority);
		return priority;
	}

	return win_prio_steps[clampi(cur_step + steps, 0, total_steps - 1)];
#else
	// positive steps are stronger than negative ones (+10 is very high, -10 is below normal)
	steps *= steps > 0 ? 5 : 10;

	return clampi(priority - steps, -15, 19);
#endif
}

void setThreadPriority(int prio) {
#ifdef _WIN32
	if (!SetThreadPriority(GetCurrentThread(), prio)) {
		ALERT(at_error, "Failed to set thread priority %d. Error code %d\n", prio, GetLastError());
	}
#else
	// set nice value
	if (setpriority(PRIO_PROCESS, 0, prio) == -1) {
		ALERT(at_error, "Failed to set thread priority %d. %s\n", prio, strerror(errno));
	}
#endif
}

void UTIL_AdjustThreadPriority(int steps)
{
	if (!steps)
		return;

	int processPrio = getProcessPriority();
	int newPrio = adjustPriority(processPrio, steps);
	setThreadPriority(newPrio);
}