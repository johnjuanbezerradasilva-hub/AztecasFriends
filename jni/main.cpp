#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>
#include <stdint.h>

MYMODCFG(local.aztecasaliados, AztecasAliados, 1.0, user)

// 1 = desativa conversao durante missoes, 0 = funciona sempre
#define ONLY_FREEROAM  0
#define SCAN_MS        500
#define PED_TYPE_GANG2 8
#define PED_TYPE_GANG8 14

typedef uint8_t (*Bool1_t)(void*);
typedef uint8_t (*Bool0_t)();
typedef void    (*Acq_t)(int, int, uint32_t);

static Bool1_t IsAlive = nullptr;
static Bool0_t IsOnMission = nullptr;
static Acq_t SetAcq = nullptr, ClearAcq = nullptr;
static uint32_t* g_timeMs = nullptr;
static uint8_t** g_pedPool = nullptr;

static void* g_lastPlayer = nullptr;
static uint32_t g_lastScan = 0;
static bool g_acqSet = false;

static void SetupFriendlyAztecas() {
    uint32_t mask = (1u << 0) | (1u << PED_TYPE_GANG2) | (1u << PED_TYPE_GANG8);
    ClearAcq(PED_TYPE_GANG8, 3, mask); // DISLIKE
    ClearAcq(PED_TYPE_GANG8, 4, mask); // HATE
    SetAcq(PED_TYPE_GANG8, 0, mask);   // RESPECT
    SetAcq(PED_TYPE_GANG8, 1, mask);   // LIKE

    ClearAcq(PED_TYPE_GANG2, 3, (1u << PED_TYPE_GANG8));
    ClearAcq(PED_TYPE_GANG2, 4, (1u << PED_TYPE_GANG8));
    SetAcq(PED_TYPE_GANG2, 0, (1u << PED_TYPE_GANG8));
    SetAcq(PED_TYPE_GANG2, 1, (1u << PED_TYPE_GANG8));
}

static inline bool IsAzteca(uint8_t* p) {
    uint16_t mdl = *(uint16_t*)(p + 0x26);
    int type = *(int*)(p + 0x59C);
    return (mdl >= 114 && mdl <= 116) || (type == PED_TYPE_GANG8);
}

DECL_HOOKv(PlayerPed_ProcessControl, void* self)
{
    PlayerPed_ProcessControl(self);
    uint32_t now = *g_timeMs;
    if(self != g_lastPlayer || now < g_lastScan) {
        g_lastPlayer = self; g_lastScan = now; g_acqSet = false;
        return;
    }
    if(now - g_lastScan < SCAN_MS) return;
    g_lastScan = now;

#if ONLY_FREEROAM
    if(IsOnMission && IsOnMission()) return;
#endif

    if(!g_acqSet) {
        SetupFriendlyAztecas();
        g_acqSet = true;
    }

    uint8_t* pp = g_pedPool ? *g_pedPool : nullptr;
    if(!pp) return;
    uint8_t *obj = *(uint8_t**)pp, *flg = *(uint8_t**)(pp + 4);
    int sz = *(int*)(pp + 8);
    if(!obj || !flg || sz <= 0) return;
    if(sz > 140) sz = 140;

    for(int i = 0; i < sz; ++i) {
        if(flg[i] & 0x80) continue;
        uint8_t* p = obj + (size_t)i * 0x7CC;
        if(p == self || !IsAlive(p)) continue;
        if(IsAzteca(p) && *(int*)(p + 0x59C) != PED_TYPE_GANG2) {
            *(int*)(p + 0x59C) = PED_TYPE_GANG2;
        }
    }
}

#define SYM(v, t, n) if(!(v = (t)aml->GetSym(h, n))) return
extern "C" void OnModLoad()
{
    void* h = aml->GetLibHandle("libGTASA.so"); if(!h) return;
    SYM(IsAlive, Bool1_t, "_ZNK4CPed7IsAliveEv");
    SYM(IsOnMission, Bool0_t, "_ZN11CTheScripts18IsPlayerOnAMissionEv");
    SYM(SetAcq, Acq_t, "_ZN8CPedType24SetPedTypeAsAcquaintanceEiij");
    SYM(ClearAcq, Acq_t, "_ZN8CPedType26ClearPedTypeAsAcquaintanceEiij");
    SYM(g_timeMs, uint32_t*, "_ZN6CTimer22m_snTimeInMillisecondsE");
    SYM(g_pedPool, uint8_t**, "_ZN6CPools11ms_pPedPoolE");

    HOOKSYM(PlayerPed_ProcessControl, h, "_ZN10CPlayerPed14ProcessControlEv");
}
