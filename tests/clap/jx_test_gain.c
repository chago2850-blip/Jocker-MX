// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
// Efecto CLAP mínimo para las pruebas: ganancia con un parámetro «Gain» (0-2, 1 por defecto).
#include <clap/clap.h>
#include <stdlib.h>
#include <string.h>

typedef struct { clap_plugin_t plugin; double gain; } gain_t;

static const char* const kFeatures[] = {CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_UTILITY, NULL};
static const clap_plugin_descriptor_t kDesc = {CLAP_VERSION_INIT, "org.jockermx.test-gain", "Ganancia de prueba", "Jocker-MX", "", "", "",
                                               "1.0", "Ganancia para las pruebas", kFeatures};

static bool g_init(const clap_plugin_t* p) { (void)p; return true; }
static void g_destroy(const clap_plugin_t* p) { free(p->plugin_data); }
static bool g_activate(const clap_plugin_t* p, double sr, uint32_t mn, uint32_t mx) { (void)p; (void)sr; (void)mn; (void)mx; return true; }
static void g_deactivate(const clap_plugin_t* p) { (void)p; }
static bool g_start(const clap_plugin_t* p) { (void)p; return true; }
static void g_stop(const clap_plugin_t* p) { (void)p; }
static void g_reset(const clap_plugin_t* p) { (void)p; }

static void apply_events(gain_t* g, const clap_input_events_t* in) {
    if (!in) return;
    const uint32_t n = in->size(in);
    for (uint32_t i = 0; i < n; ++i) {
        const clap_event_header_t* h = in->get(in, i);
        if (h->space_id == CLAP_CORE_EVENT_SPACE_ID && h->type == CLAP_EVENT_PARAM_VALUE) {
            const clap_event_param_value_t* e = (const clap_event_param_value_t*)h;
            if (e->param_id == 0) g->gain = e->value;
        }
    }
}

static clap_process_status g_process(const clap_plugin_t* p, const clap_process_t* pr) {
    gain_t* g = (gain_t*)p->plugin_data;
    apply_events(g, pr->in_events);
    for (uint32_t c = 0; c < 2; ++c)
        for (uint32_t i = 0; i < pr->frames_count; ++i)
            pr->audio_outputs[0].data32[c][i] = pr->audio_inputs[0].data32[c][i] * (float)g->gain;
    return CLAP_PROCESS_CONTINUE;
}

static uint32_t ports_count(const clap_plugin_t* p, bool in) { (void)p; (void)in; return 1; }
static bool ports_get(const clap_plugin_t* p, uint32_t i, bool in, clap_audio_port_info_t* info) {
    (void)p; (void)in;
    if (i != 0) return false;
    memset(info, 0, sizeof *info);
    info->id = 0;
    strcpy(info->name, "main");
    info->flags = CLAP_AUDIO_PORT_IS_MAIN;
    info->channel_count = 2;
    info->port_type = CLAP_PORT_STEREO;
    info->in_place_pair = CLAP_INVALID_ID;
    return true;
}
static const clap_plugin_audio_ports_t kPorts = {ports_count, ports_get};

static uint32_t params_count(const clap_plugin_t* p) { (void)p; return 1; }
static bool params_info(const clap_plugin_t* p, uint32_t i, clap_param_info_t* info) {
    (void)p;
    if (i != 0) return false;
    memset(info, 0, sizeof *info);
    info->id = 0;
    info->flags = CLAP_PARAM_IS_AUTOMATABLE;
    strcpy(info->name, "Gain");
    info->min_value = 0; info->max_value = 2; info->default_value = 1;
    return true;
}
static bool params_value(const clap_plugin_t* p, clap_id id, double* v) {
    if (id != 0) return false;
    *v = ((gain_t*)p->plugin_data)->gain;
    return true;
}
static bool params_to_text(const clap_plugin_t* p, clap_id id, double v, char* out, uint32_t n) { (void)p; (void)id; (void)v; if (n) out[0] = 0; return false; }
static bool params_from_text(const clap_plugin_t* p, clap_id id, const char* t, double* v) { (void)p; (void)id; (void)t; (void)v; return false; }
static void params_flush(const clap_plugin_t* p, const clap_input_events_t* in, const clap_output_events_t* out) { (void)out; apply_events((gain_t*)p->plugin_data, in); }
static const clap_plugin_params_t kParams = {params_count, params_info, params_value, params_to_text, params_from_text, params_flush};

static const void* g_ext(const clap_plugin_t* p, const char* id) {
    (void)p;
    if (!strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &kPorts;
    if (!strcmp(id, CLAP_EXT_PARAMS)) return &kParams;
    return NULL;
}
static void g_main(const clap_plugin_t* p) { (void)p; }

static uint32_t f_count(const clap_plugin_factory_t* f) { (void)f; return 1; }
static const clap_plugin_descriptor_t* f_desc(const clap_plugin_factory_t* f, uint32_t i) { (void)f; return i == 0 ? &kDesc : NULL; }
static const clap_plugin_t* f_create(const clap_plugin_factory_t* f, const clap_host_t* host, const char* id) {
    (void)f; (void)host;
    if (strcmp(id, kDesc.id) != 0) return NULL;
    gain_t* g = (gain_t*)calloc(1, sizeof(gain_t));
    g->gain = 1.0;
    g->plugin.desc = &kDesc;
    g->plugin.plugin_data = g;
    g->plugin.init = g_init; g->plugin.destroy = g_destroy;
    g->plugin.activate = g_activate; g->plugin.deactivate = g_deactivate;
    g->plugin.start_processing = g_start; g->plugin.stop_processing = g_stop;
    g->plugin.reset = g_reset; g->plugin.process = g_process;
    g->plugin.get_extension = g_ext; g->plugin.on_main_thread = g_main;
    return &g->plugin;
}
static const clap_plugin_factory_t kFactory = {f_count, f_desc, f_create};

static bool e_init(const char* path) { (void)path; return true; }
static void e_deinit(void) {}
static const void* e_factory(const char* id) { return !strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? &kFactory : NULL; }

CLAP_EXPORT const clap_plugin_entry_t clap_entry = {CLAP_VERSION_INIT, e_init, e_deinit, e_factory};
