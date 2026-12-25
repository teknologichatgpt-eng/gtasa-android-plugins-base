#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/menu/menu.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/ai/PedGroups.h>
#include <plugin-sdk/game_sa/entity/PlayerPed.h>
#include <plugin-sdk/game_sa/utils/PoolUtils.h>
#include <plugin-sdk/renderware/RpAtomic.h>
#include <plugin-sdk/renderware/RpClump.h>
#include <plugin-sdk/renderware/RpGeometry.h>
#include <plugin-sdk/renderware/RpMaterial.h>

#include <algorithm>
#include <vector>

MYMOD(xavion.warnanpc, WarnaNPC, 1.5, 0xavion)

namespace {

struct SavedColor {
    RpMaterial *material;
    RwRGBA color;
};

struct SavedFlags {
    RpGeometry *geometry;
    RwUInt32 flags;
};

std::vector<SavedColor> g_colors;
std::vector<SavedFlags> g_flags;

bool g_enabled = true;

// CJ Invisible
bool g_invisible = false;
bool g_visibilitySaved = false;
bool g_originalVisibility = true;
CPed *g_visibilityPed = nullptr;

// Pengawal
int g_request = 0;
std::vector<int> g_guards;


// ==============================
// WARNA NPC (LEBIH TERANG)
// ==============================

RpMaterial *TintMaterial(RpMaterial *material, void *data) {
    g_colors.push_back({material, material->color});

    RwRGBA color = *static_cast<RwRGBA *>(data);
    color.alpha = material->color.alpha;   // kekalkan alpha asal
    material->color = color;

    return material;
}

RpAtomic *TintAtomic(RpAtomic *atomic, void *data) {
    RpGeometry *geometry = atomic->geometry;

    if (geometry) {
        g_flags.push_back({geometry, geometry->flags});

        geometry->flags |= rpGEOMETRYMODULATEMATERIALCOLOR;

        RpGeometryForAllMaterials(
            geometry,
            TintMaterial,
            data
        );
    }

    return atomic;
}

void BeforePedRender(CPed *ped) {
    if (!g_enabled || !ped ||
        !ped->m_pRwClump ||
        ped == FindPlayerPed(-1))
        return;

    bool dead = ped->m_fHealth <= 0.0f;
    bool hurt = !dead && ped->m_fHealth < ped->m_fMaxHealth;

    RwRGBA tint;

    if (dead) {
        // MERAH LEBIH TERANG
        tint.red   = 255;
        tint.green = 25;
        tint.blue  = 25;
    }
    else if (hurt) {
        // KUNING / OREN LEBIH TERANG
        tint.red   = 255;
        tint.green = 200;
        tint.blue  = 0;
    }
    else {
        // HIJAU LEBIH TERANG
        tint.red   = 30;
        tint.green = 255;
        tint.blue  = 60;
    }

    tint.alpha = 255;

    RpClumpForAllAtomics(
        ped->m_pRwClump,
        TintAtomic,
        &tint
    );
}

void AfterPedRender(CPed *) {
    for (auto it = g_colors.rbegin();
         it != g_colors.rend(); ++it) {
        it->material->color = it->color;
    }

    for (auto it = g_flags.rbegin();
         it != g_flags.rend(); ++it) {
        it->geometry->flags = it->flags;
    }

    g_colors.clear();
    g_flags.clear();
}


// ==============================
// CJ INVISIBLE
// ==============================

void UpdatePlayerVisibility() {
    CPlayerPed *player = FindPlayerPed(-1);

    if (!player) {
        g_visibilityPed = nullptr;
        g_visibilitySaved = false;
        return;
    }

    if (g_invisible) {

        // Simpan keadaan asal CJ
        if (g_visibilityPed != player) {
            g_visibilityPed = player;
            g_originalVisibility = player->bIsVisible;
            g_visibilitySaved = true;
        }

        // Sembunyikan CJ
        player->bIsVisible = false;

    } else if (g_visibilitySaved) {

        // Pulihkan keadaan asal CJ
        if (g_visibilityPed == player) {
            player->bIsVisible = g_originalVisibility;
        }

        g_visibilitySaved = false;
        g_visibilityPed = nullptr;
    }
}


// ==============================
// SISTEM PENGAWAL
// ==============================

void ProcessGuards() {

    // Kemas kini keadaan CJ Invisible
    UpdatePlayerVisibility();

    int request = g_request;
    g_request = 0;

    if (request == 0)
        return;

    CPlayerPed *player = FindPlayerPed(-1);

    if (!player)
        return;

    // Bubar pengawal
    if (request == 2) {
        player->DisbandPlayerGroup();
        g_guards.clear();
        return;
    }

    CPedGroup *group = CPedGroups::GetPedsGroup(player);

    if (!group)
        return;

    CPed *nearest = nullptr;
    int nearestRef = -1;

    float best = 15.0f * 15.0f;

    PoolUtils::ForEachPed([&](CPed *ped) {

        if (ped == player ||
            ped->m_fHealth <= 0.0f ||
            ped->bInVehicle)
            return;

        if (ped->m_nCreatedBy == 2)
            return;

        int ref;

        if (!PoolUtils::GetRef(
            CPools::ms_pPedPool,
            ped,
            ref
        ))
            return;

        if (std::find(
            g_guards.begin(),
            g_guards.end(),
            ref
        ) != g_guards.end())
            return;

        float distance = player->GetDistanceSqrTo(ped);

        if (distance < best) {
            best = distance;
            nearest = ped;
            nearestRef = ref;
        }
    });

    if (nearest) {
        group->m_membership.AddFollower(nearest);
        group->m_intelligence.Process();

        player->ForceGroupToAlwaysFollow(true);

        g_guards.push_back(nearestRef);
    }
}

} // namespace


// ==============================
// MOD DIMULAKAN
// ==============================

ON_MOD_LOAD() {

    logger->SetTag("WarnaNPC");

    Events::pedRenderEvent.before += BeforePedRender;
    Events::pedRenderEvent.after  += AfterPedRender;

    Events::gameProcessEvent += ProcessGuards;

    Menu::Init();

    // Menu warna NPC
    Menu::AddOption(
        Menu::Tab::Display,
        "Warna NPC",
        {"Off", "On"},
        1,
        [](int, int value, void *) {
            g_enabled = value == 1;
        }
    );

    // Menu pengawal
    Menu::AddOption(
        Menu::Tab::Display,
        "Pengawal",
        {"Tiada", "Tambah 1", "Bubar"},
        0,
        [](int, int value, void *) {
            g_request = value;
        }
    );

    // Menu CJ Invisible
    Menu::AddOption(
        Menu::Tab::Display,
        "CJ Invisible",
        {"Off", "On"},
        0,
        [](int, int value, void *) {
            g_invisible = value == 1;
        }
    );

    logger->Info("WarnaNPC aktif - Hijau & Merah lebih terang");
}
