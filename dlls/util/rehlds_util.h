// header for calling rehlds functions without including rehlds headers, which may cause conflicts

#include "Platform.h"

struct PerfMetrics;
typedef struct model_s model_t;
typedef struct edict_s edict_t;

void rehlds_set_perf_timings(PerfMetrics* metrics);

void rehlds_init();

model_t* rehlds_get_model(int modelidx);

// Returns false if Steam hasn't confirmed yet that the player owns the Steam ID they joined with. Until then
// they could be using someone else's, so don't give them anything important because of it.
// Always true on engines that can't tell (other than ReHLDS, or its API is older than 3.16).
EXPORT bool rehlds_IsSteamConfirmed(edict_t* player);