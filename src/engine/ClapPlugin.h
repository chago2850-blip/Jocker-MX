// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>
#include <QVector>
#include <atomic>
#include <memory>
#include <vector>

struct clap_plugin;
struct clap_plugin_entry;
struct clap_plugin_params;
class QLibrary;

namespace jx {

// Efecto de terceros en formato CLAP (estándar abierto, licencia MIT): se carga en un deck y procesa su audio
// después de los efectos propios. Sin ventana del plugin: sus parámetros se muestran como perillas genéricas.
class ClapPlugin {
public:
    struct Info { QString path, id, name, vendor; int index = 0; };
    struct Param { uint32_t id = 0; QString name; double min = 0, max = 1, def = 0, value = 0; };

    // Carpetas estándar de CLAP en este sistema (más CLAP_PATH)
    static QStringList searchPaths();
    // Efectos (no instrumentos) que hay en esas carpetas, o en `dirs` si se dan
    static QVector<Info> scan(const QStringList& dirs = {});

    static std::unique_ptr<ClapPlugin> load(const QString& path, const QString& id, double sampleRate, int maxBlock, QString* error);
    ~ClapPlugin();

    QString name() const { return m_name; }
    QString id() const { return m_id; }
    QString path() const { return m_path; }
    QVector<Param> params() const;
    void setParam(uint32_t id, double value);       // hilo de la interfaz: se aplica en el próximo bloque

    // Hilo de audio: procesa en sitio un bloque estéreo intercalado
    void process(float* interleaved, int frames);
    std::atomic<bool> bypass{false};

private:
    ClapPlugin() = default;
    std::unique_ptr<QLibrary> m_lib;
    const clap_plugin_entry* m_entry = nullptr;
    const clap_plugin* m_plugin = nullptr;
    const clap_plugin_params* m_params = nullptr;
    QString m_name, m_id, m_path;
    bool m_started = false, m_activated = false;
    int m_maxBlock = 4096;
    std::vector<float> m_inL, m_inR, m_outL, m_outR;
    int64_t m_time = 0;
    // Cola de cambios de parámetros (un escritor, un lector)
    struct Pending { uint32_t id; double value; };
    static constexpr int kQueue = 256;
    Pending m_queue[kQueue];
    std::atomic<int> m_qw{0}, m_qr{0};
    QVector<Param> m_paramCache;
    struct Host;
    std::unique_ptr<Host> m_host;
};

} // namespace jx
