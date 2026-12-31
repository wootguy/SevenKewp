#pragma once

// extra player state synced using network messages
struct ModPlayerState {
	int pmodelanim;
	float pmodelfps;
	uint64_t weaponBits; // currently held weapons

	// calculated client-side
	float pmodelAnimTime;
};

#define MAX_MOD_PLAYER_STATES 33 // the local player's state is stored by entity index (1-32)

extern ModPlayerState g_modPlayerStates[MAX_MOD_PLAYER_STATES];

ModPlayerState& GetLocalPlayerState();
