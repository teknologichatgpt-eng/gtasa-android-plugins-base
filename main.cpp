#pragma once
#include <mod/menu/menu.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/engine/TrafficLights.h>
#include <plugin-sdk/game_sa/entity/PlayerPed.h>
#include <plugin-sdk/game_sa/entity/Vehicle.h>
#include <plugin-sdk/game_sa/utils/PoolUtils.h>

namespace Traffic {
static bool enabled = true;
static int frame = 0;
static int cooldown = 0;
static bool wasRed = false;

static void CalmTraffic() {
    CPlayerPed *player = FindPlayerPed(-1);
    PoolUtils::ForEachVehicle([player](CVehicle *car) {
        if (!car || car->m_nCreatedBy != RANDOM_VEHICLE || !car->m_pDriver)
            return;
        if (car->m_pDriver == player || car->IsLawEnforcementVehicle())
            return;
        car->m_autoPilot.m_nCarDrivingStyle = DRIVINGSTYLE_STOP_FOR_CARS;
        if (car->m_autoPilot.m_nCruiseSpeed > 15)
            car->m_autoPilot.m_nCruiseSpeed = 15;
    });
}

static bool PoliceNearby(CPlayerPed *player) {
    if (!player)
        return false;
    bool found = false;
    PoolUtils::ForEachVehicle([player, &found](CVehicle *car) {
        if (found || !car || !car->m_pDriver)
            return;
        if (car->m_pDriver != player && car->IsLawEnforcementVehicle() &&
            player->GetDistanceSqrTo(car) < 40.0f * 40.0f)
            found = true;
    });
    return found;
}

static void Process() {
    if (!enabled) {
        wasRed = false;
        return;
    }

    if (++frame >= 30) {
        frame = 0;
        CalmTraffic();
    }

    if (cooldown > 0)
        --cooldown;

    CPlayerPed *player = FindPlayerPed(-1);
    if (!player || !player->bInVehicle || !player->m_pVehicle ||
        player->m_pVehicle->m_pDriver != player) {
        wasRed = false;
        return;
    }

    CVehicle *car = player->m_pVehicle;
    float kmh = car->m_vecMoveSpeed.Magnitude() * 180.0f;
    bool red = CTrafficLights::ShouldCarStopForLight(car, false) != 0;
    bool ranRed = wasRed && !red && kmh > 30.0f;
    wasRed = red;

    if (cooldown == 0 && (ranRed || kmh > 100.0f) && PoliceNearby(player)) {
        player->SetWantedLevelNoDrop(1);
        cooldown = 600;
    }
}
} // namespace Traffic

static void InitTraffic() {
    Events::gameProcessEvent += Traffic::Process;
    Menu::AddOption(Menu::Tab::Display, "Trafik AI", {"Off", "On"}, 1,
                    [](int, int value, void *) { Traffic::enabled = value == 1; });
}
