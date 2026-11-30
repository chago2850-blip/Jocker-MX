// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
//
// La parte de la API de HIDAPI que usa Jocker-MX, en Linux, directamente sobre /dev/hidraw y sysfs
// (sin libudev, para no sumar dependencias al .deb/.rpm). Windows y macOS usan los backends de HIDAPI.
#include "hidapi.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <string>
#include <unistd.h>
#include <vector>

struct hid_device_ {
    int fd = -1;
    std::string sysfs;   // /sys/class/hidraw/hidrawN/device
};

namespace {

std::string readFile(const std::string& path) {
    std::string out;
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return out;
    char buf[4096];
    for (;;) {
        const ssize_t n = ::read(fd, buf, sizeof buf);
        if (n <= 0) break;
        out.append(buf, static_cast<size_t>(n));
    }
    ::close(fd);
    return out;
}

wchar_t* wdup(const std::string& s) {
    auto* w = static_cast<wchar_t*>(std::calloc(s.size() + 1, sizeof(wchar_t)));
    std::mbstowcs(w, s.c_str(), s.size());
    return w;
}

std::string ueventValue(const std::string& uevent, const char* key) {
    const std::string k = std::string(key) + "=";
    size_t p = 0;
    while (p < uevent.size()) {
        const size_t e = uevent.find('\n', p);
        const std::string line = uevent.substr(p, e == std::string::npos ? std::string::npos : e - p);
        if (line.compare(0, k.size(), k) == 0) return line.substr(k.size());
        if (e == std::string::npos) break;
        p = e + 1;
    }
    return {};
}

// Página de uso y uso de la primera colección del descriptor (para distinguir teclados y ratones)
void topUsage(const std::string& d, unsigned short* page, unsigned short* usage) {
    *page = *usage = 0;
    size_t i = 0;
    while (i < d.size()) {
        const unsigned char b = static_cast<unsigned char>(d[i]);
        if (b == 0xFE) { i += 3 + (i + 1 < d.size() ? static_cast<unsigned char>(d[i + 1]) : 0); continue; }   // ítem largo
        const int size = (b & 3) == 3 ? 4 : (b & 3);
        unsigned v = 0;
        for (int k = 0; k < size && i + 1 + k < d.size(); ++k) v |= static_cast<unsigned>(static_cast<unsigned char>(d[i + 1 + k])) << (8 * k);
        const int tag = b & 0xFC;
        if (tag == 0x04 && !*page) *page = static_cast<unsigned short>(v);
        else if (tag == 0x08 && !*usage) *usage = static_cast<unsigned short>(v);
        else if (tag == 0xA0) return;   // Collection: ya tenemos la de arriba
        i += 1 + size;
    }
}

} // namespace

extern "C" {

int HID_API_EXPORT HID_API_CALL hid_init(void) { return 0; }
int HID_API_EXPORT HID_API_CALL hid_exit(void) { return 0; }

struct hid_device_info HID_API_EXPORT* HID_API_CALL hid_enumerate(unsigned short vendor_id, unsigned short product_id) {
    hid_device_info* head = nullptr;
    hid_device_info** tail = &head;
    DIR* dir = ::opendir("/sys/class/hidraw");
    if (!dir) return nullptr;
    std::vector<std::string> names;
    while (dirent* e = ::readdir(dir))
        if (std::strncmp(e->d_name, "hidraw", 6) == 0) names.emplace_back(e->d_name);
    ::closedir(dir);
    for (const std::string& n : names) {
        const std::string dev = "/sys/class/hidraw/" + n + "/device";
        const std::string ue = readFile(dev + "/uevent");
        unsigned bus = 0, vid = 0, pid = 0;
        if (std::sscanf(ueventValue(ue, "HID_ID").c_str(), "%x:%x:%x", &bus, &vid, &pid) != 3) continue;
        if ((vendor_id && vid != vendor_id) || (product_id && pid != product_id)) continue;
        auto* info = static_cast<hid_device_info*>(std::calloc(1, sizeof(hid_device_info)));
        info->path = strdup(("/dev/" + n).c_str());
        info->vendor_id = static_cast<unsigned short>(vid);
        info->product_id = static_cast<unsigned short>(pid);
        info->serial_number = wdup(ueventValue(ue, "HID_UNIQ"));
        info->product_string = wdup(ueventValue(ue, "HID_NAME"));
        info->manufacturer_string = wdup("");
        info->interface_number = -1;
        info->bus_type = bus == 3 ? HID_API_BUS_USB : bus == 5 ? HID_API_BUS_BLUETOOTH : HID_API_BUS_UNKNOWN;
        topUsage(readFile(dev + "/report_descriptor"), &info->usage_page, &info->usage);
        *tail = info;
        tail = &info->next;
    }
    return head;
}

void HID_API_EXPORT HID_API_CALL hid_free_enumeration(struct hid_device_info* devs) {
    while (devs) {
        hid_device_info* next = devs->next;
        std::free(devs->path);
        std::free(devs->serial_number);
        std::free(devs->manufacturer_string);
        std::free(devs->product_string);
        std::free(devs);
        devs = next;
    }
}

HID_API_EXPORT hid_device* HID_API_CALL hid_open_path(const char* path) {
    int fd = ::open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) fd = ::open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return nullptr;
    auto* d = new hid_device_;
    d->fd = fd;
    const char* base = std::strrchr(path, '/');
    d->sysfs = std::string("/sys/class/hidraw/") + (base ? base + 1 : path) + "/device";
    return d;
}

int HID_API_EXPORT HID_API_CALL hid_read_timeout(hid_device* dev, unsigned char* data, size_t length, int milliseconds) {
    if (!dev || dev->fd < 0) return -1;
    pollfd p{dev->fd, POLLIN, 0};
    const int r = ::poll(&p, 1, milliseconds);
    if (r == 0) return 0;
    if (r < 0) return errno == EINTR ? 0 : -1;
    if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) return -1;   // desconectado
    const ssize_t n = ::read(dev->fd, data, length);
    if (n < 0) return errno == EAGAIN || errno == EINTR ? 0 : -1;
    return static_cast<int>(n);
}

int HID_API_EXPORT HID_API_CALL hid_write(hid_device* dev, const unsigned char* data, size_t length) {
    if (!dev || dev->fd < 0) return -1;
    return static_cast<int>(::write(dev->fd, data, length));
}

int HID_API_EXPORT HID_API_CALL hid_get_report_descriptor(hid_device* dev, unsigned char* buf, size_t buf_size) {
    if (!dev) return -1;
    const std::string d = readFile(dev->sysfs + "/report_descriptor");
    if (d.empty()) return -1;
    const size_t n = std::min(d.size(), buf_size);
    std::memcpy(buf, d.data(), n);
    return static_cast<int>(n);
}

void HID_API_EXPORT HID_API_CALL hid_close(hid_device* dev) {
    if (!dev) return;
    if (dev->fd >= 0) ::close(dev->fd);
    delete dev;
}

HID_API_EXPORT const wchar_t* HID_API_CALL hid_error(hid_device*) { return L"hidraw"; }

} // extern "C"
