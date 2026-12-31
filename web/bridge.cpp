// Puente entre el nucleo PRIM (C++20) y el navegador (WebAssembly).
// No contiene logica de vuelo: copia entradas, llama al nucleo y copia salidas.
//
// JavaScript lee y escribe directamente en la memoria del modulo:
//   in_ptr()     float[IN_COUNT]    controles. JS escribe, y el nucleo puede modificarlos (AP, trim)
//   out_ptr()    float[OUT_COUNT]   estado. Solo lectura
//   faults_ptr() bool[46]           mismo orden que struct Faults
//   txt_ptr()    texto UTF-8        linea 1: callout GPWS; despues, un aviso por linea separado con tabs
//
// Si cambia el orden o el tamano de algo, sube ABI_VERSION y actualiza index.html y test/smoke.mjs.
#include "alerts.h"
#include "prim_core.h"
#include "sim_types.h"

#include <memory>
#include <string>

#define WASM_EXPORT extern "C" __attribute__((visibility("default")))

namespace {

constexpr int ABI_VERSION = 1;
constexpr int FAULT_COUNT = 46;
static_assert(sizeof(Faults) == FAULT_COUNT, "Cambio struct Faults: actualiza FN en index.html y sube ABI_VERSION");

enum In {
    PITCH, ROLL, THRUST, FLAPS, SPEEDBRAKE, TRIM, AUTO_TRIM,
    AP_SPD, AP_HDG, AP_ALT, AP_VS, ATHR, TGT_SPD, TGT_HDG, TGT_ALT, TGT_VS,
    WIND_SPEED, WIND_DIR, TURBULENCE, WINDSHEAR, SENSOR_OVERRIDE,
    ENG1_RUN, ENG2_RUN, ENG1_FIRE, ENG2_FIRE, APU_RUN, APU_FIRE,
    IN_COUNT
};
constexpr int OUT_COUNT = 43;

struct Simulation {
    PilotInput pilot;
    Sensors sensors;
    Faults faults;
    AlertManager alerts;
    PrimCore prim;
    FlapsPosition flaps = FlapsPosition::RETRACTED;
    AutopilotState ap;
    TrimSystem trim;
    Speedbrakes speedbrakes;
    LandingGear gear;
    FlightPhase phase = FlightPhase::PREFLIGHT;
    HydraulicSystem hydraulics;
    EngineState engines;
    APUState apu;
    Weather weather;
    bool sensor_override = false;
};

std::unique_ptr<Simulation> sim;
float in[IN_COUNT];
float out[OUT_COUNT];
std::string text;

bool on(In i) { return in[i] > 0.5f; }

void readInputs() {
    Simulation& s = *sim;
    s.pilot = {in[PITCH], in[ROLL], in[THRUST]};
    s.flaps = static_cast<FlapsPosition>(static_cast<int>(in[FLAPS]));
    s.speedbrakes.position = in[SPEEDBRAKE];
    s.trim.pitch_trim_deg = in[TRIM];
    s.trim.auto_trim = on(AUTO_TRIM);
    s.ap.spd_mode = on(AP_SPD);
    s.ap.hdg_mode = on(AP_HDG);
    s.ap.alt_mode = on(AP_ALT);
    s.ap.vs_mode = on(AP_VS);
    s.ap.autothrust = on(ATHR);
    s.ap.target_spd_knots = in[TGT_SPD];
    s.ap.target_hdg_deg = in[TGT_HDG];
    s.ap.target_alt_ft = in[TGT_ALT];
    s.ap.target_vs_fpm = in[TGT_VS];
    s.weather = {in[WIND_SPEED], in[WIND_DIR], in[TURBULENCE], in[WINDSHEAR]};
    s.sensor_override = on(SENSOR_OVERRIDE);
    s.engines.engine1_running = on(ENG1_RUN);
    s.engines.engine2_running = on(ENG2_RUN);
    s.engines.engine1_fire = on(ENG1_FIRE);
    s.engines.engine2_fire = on(ENG2_FIRE);
    s.apu.running = on(APU_RUN);
    s.apu.fire = on(APU_FIRE);
}

// El nucleo puede apagar el AP o mover el trim. Sin este paso, el siguiente
// readInputs() volveria a encender lo que el nucleo acaba de desconectar.
void writeInputs() {
    const Simulation& s = *sim;
    const float values[IN_COUNT] = {
        s.pilot.pitch, s.pilot.roll, s.pilot.thrust, static_cast<float>(s.flaps),
        s.speedbrakes.position, s.trim.pitch_trim_deg, static_cast<float>(s.trim.auto_trim),
        static_cast<float>(s.ap.spd_mode), static_cast<float>(s.ap.hdg_mode),
        static_cast<float>(s.ap.alt_mode), static_cast<float>(s.ap.vs_mode),
        static_cast<float>(s.ap.autothrust),
        s.ap.target_spd_knots, s.ap.target_hdg_deg, s.ap.target_alt_ft, s.ap.target_vs_fpm,
        s.weather.wind_speed_knots, s.weather.wind_direction_deg,
        s.weather.turbulence_intensity, s.weather.windshear_intensity,
        static_cast<float>(s.sensor_override),
        static_cast<float>(s.engines.engine1_running), static_cast<float>(s.engines.engine2_running),
        static_cast<float>(s.engines.engine1_fire), static_cast<float>(s.engines.engine2_fire),
        static_cast<float>(s.apu.running), static_cast<float>(s.apu.fire)};
    for (int i = 0; i < IN_COUNT; ++i) in[i] = values[i];
}

void writeOutputs() {
    const Simulation& s = *sim;
    const auto& fctl = s.prim.fctl_status();
    const auto& v = s.prim.vspeeds();
    const auto& buss = s.prim.buss_data();
    const auto& eng = s.prim.engine_data();
    const auto& surf = s.prim.surfaces();
    const float values[] = {
        s.sensors.ias_knots, s.sensors.aoa_deg, s.sensors.nz, s.sensors.altitude_ft, s.sensors.vs_fpm,
        s.sensors.mach, s.sensors.tat_c, s.sensors.pitch_deg, s.sensors.roll_deg, s.sensors.heading_deg,
        surf.elevator_deg, surf.aileron_deg,
        static_cast<float>(fctl.law), static_cast<float>(fctl.elac1_avail), static_cast<float>(fctl.elac2_avail),
        static_cast<float>(fctl.sec1_avail), static_cast<float>(fctl.sec2_avail), static_cast<float>(fctl.sec3_avail),
        static_cast<float>(fctl.alpha_prot), static_cast<float>(fctl.alpha_floor), static_cast<float>(fctl.high_speed_prot),
        eng.n1_percent, eng.n2_percent, eng.egt_c, eng.fuel_flow,
        v.vls, v.vmax, v.green_dot,
        static_cast<float>(buss.active), buss.target_pitch_min, buss.target_pitch_max,
        buss.target_thrust_min, buss.target_thrust_max,
        static_cast<float>(s.gear.position), s.gear.transit_timer, static_cast<float>(s.gear.weight_on_wheels),
        static_cast<float>(s.phase),
        static_cast<float>(s.hydraulics.green_avail), static_cast<float>(s.hydraulics.blue_avail),
        static_cast<float>(s.hydraulics.yellow_avail),
        static_cast<float>(s.alerts.masterWarningOn()), static_cast<float>(s.alerts.masterCautionOn()),
        s.trim.pitch_trim_deg};
    static_assert(sizeof(values) / sizeof(float) == OUT_COUNT);
    for (int i = 0; i < OUT_COUNT; ++i) out[i] = values[i];
}

void appendAlerts(AlertLevel level) {
    for (const Alert* a : sim->alerts.getShownSorted(level)) {
        text += std::to_string(a->id) + '\t' + std::to_string(static_cast<int>(a->level)) + '\t' +
                (a->active ? '1' : '0') + '\t' + (a->acknowledged ? '1' : '0') + '\t' + a->text;
        for (const auto& action : a->ecam_actions) text += '\t' + action;
        text += '\n';
    }
}

void publish() {
    writeInputs();
    writeOutputs();
    text = sim->prim.gpws_callouts().current_callout + '\n';
    appendAlerts(AlertLevel::WARNING);
    appendAlerts(AlertLevel::CAUTION);
    appendAlerts(AlertLevel::MEMO);
}

}  // namespace

WASM_EXPORT int abi_version() { return ABI_VERSION; }
WASM_EXPORT float* in_ptr() { return in; }
WASM_EXPORT float* out_ptr() { return out; }
WASM_EXPORT int in_count() { return IN_COUNT; }
WASM_EXPORT int out_count() { return OUT_COUNT; }
WASM_EXPORT bool* faults_ptr() { return reinterpret_cast<bool*>(&sim->faults); }
WASM_EXPORT int faults_size() { return FAULT_COUNT; }
WASM_EXPORT const char* txt_ptr() { return text.data(); }
WASM_EXPORT int txt_len() { return static_cast<int>(text.size()); }

// 0: estacionado, 1: crucero a 10,000 ft, 2: crucero a 37,000 ft
WASM_EXPORT void reset(int scenario) {
    sim = std::make_unique<Simulation>();
    applyStartupScenario(static_cast<StartupScenario>(scenario), sim->sensors, sim->pilot, sim->ap, sim->gear, sim->engines);
    sim->gear.target_position = sim->gear.position;
    publish();
}

// Mismo orden que el ciclo de main.cpp
WASM_EXPORT void step(float dt) {
    Simulation& s = *sim;
    readInputs();
    s.phase = s.prim.detectFlightPhase(s.sensors, s.gear, s.engines);
    s.prim.update(s.pilot, s.sensors, s.faults, s.flaps, dt, s.alerts, s.ap, s.trim, s.gear, s.hydraulics, s.engines, s.apu);
    if (!s.sensor_override) {
        s.prim.updateFlightDynamics(s.sensors, s.pilot, s.flaps, dt, s.ap, s.speedbrakes, s.gear, s.weather, s.engines, s.trim, s.faults);
    }
    s.prim.updateGPWS(s.sensors, s.gear, s.weather, dt);
    publish();
}

// 0 IAS, 1 AoA, 2 altitud, 3 V/S, 4 Mach, 5 cabeceo, 6 alabeo, 7 rumbo
WASM_EXPORT void set_sensor(int index, float value) {
    Sensors& s = sim->sensors;
    float* fields[] = {&s.ias_knots, &s.aoa_deg, &s.altitude_ft, &s.vs_fpm, &s.mach, &s.pitch_deg, &s.roll_deg, &s.heading_deg};
    if (index < 0 || index >= 8) return;
    *fields[index] = value;
    writeOutputs();
}

WASM_EXPORT void gear(int down) {
    LandingGear& g = sim->gear;
    const GearPosition target = down ? GearPosition::DOWN : GearPosition::UP;
    if (!down && g.weight_on_wheels) return;
    if (g.position == target || (g.position == GearPosition::TRANSIT && g.target_position == target)) return;
    g.target_position = target;
    g.position = GearPosition::TRANSIT;
    g.transit_timer = 0.0f;
}

WASM_EXPORT void clr() { sim->alerts.clearVisible(); publish(); }
WASM_EXPORT void rcl() { sim->alerts.recallCleared(); publish(); }
