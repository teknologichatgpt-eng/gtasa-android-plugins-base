#include <mod/amlmod.h>
#include <mod/logger.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/entity/PlayerPed.h>
#include <plugin-sdk/renderware/RpAtomic.h>
#include <plugin-sdk/renderware/RpClump.h>
#include <plugin-sdk/renderware/RpGeometry.h>
#include <plugin-sdk/renderware/RpMaterial.h>

#include <vector>

MYMOD(xavion.warnanpc, WarnaNPC, 1.0, 0xavion)

namespace {
struct SavedColor { RpMaterial *material; RwRGBA color; };
struct SavedFlags { RpGeometry *geometry; RwUInt32 flags; };

std::vector<SavedColor> g_colors;
std::vector<SavedFlags> g_flags;

RpMaterial *TintMaterial(RpMaterial *material, void *data) {
    g_colors.push_back({material, material->color});
    RwRGBA color = *static_cast<RwRGBA *>(data);
    color.alpha = material->color.alpha;
    material->color = color;
    return material;
}

RpAtomic *TintAtomic(RpAtomic *atomic, void *data) {
    RpGeometry *geometry = atomic->geometry;
    if (geometry) {
        g_flags.push_back({geometry, geometry->flags});
        geometry->flags |= rpGEOMETRYMODULATEMATERIALCOLOR;
        RpGeometryForAllMaterials(geometry, TintMaterial, data);
    }
    return atomic;
}

void BeforePedRender(CPed *ped) {
    if (!ped || !ped->m_pRwClump || ped == FindPlayerPed(-1))
        return;

    bool alive = ped->m_fHealth > 0.0f;
    RwRGBA tint;
    tint.red = alive ? 0 : 255;
    tint.green = alive ? 255 : 0;
    tint.blue = 0;
    tint.alpha = 255;
    RpClumpForAllAtomics(ped->m_pRwClump, TintAtomic, &tint);
}

void AfterPedRender(CPed *) {
    for (auto it = g_colors.rbegin(); it != g_colors.rend(); ++it)
        it->material->color = it->color;
    for (auto it = g_flags.rbegin(); it != g_flags.rend(); ++it)
        it->geometry->flags = it->flags;
    g_colors.clear();
    g_flags.clear();
}
} // namespace

ON_MOD_LOAD() {
    logger->SetTag("WarnaNPC");
    Events::pedRenderEvent.before += BeforePedRender;
    Events::pedRenderEvent.after += AfterPedRender;
    logger->Info("WarnaNPC aktif");
}
