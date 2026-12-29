// SPDX-License-Identifier: GPL-2.0-or-later
#include "files.h"
#include "clipboard.h"
#include <QFile>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

namespace
{
struct Clipboard {
    wl_seat *seat = nullptr;
    ext_data_control_manager_v1 *manager = nullptr;
    QByteArray png;
    bool active = true;

    static void global(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t)
    {
        auto self = static_cast<Clipboard *>(data);
        if (!self->seat && !strcmp(interface, wl_seat_interface.name))
            self->seat = static_cast<wl_seat *>(wl_registry_bind(registry, name, &wl_seat_interface, 1));
        if (!strcmp(interface, ext_data_control_manager_v1_interface.name))
            self->manager = static_cast<ext_data_control_manager_v1 *>(
                wl_registry_bind(registry, name, &ext_data_control_manager_v1_interface, 1));
    }

    static void discard(void *, ext_data_control_device_v1 *, ext_data_control_offer_v1 *offer)
    {
        if (offer)
            ext_data_control_offer_v1_destroy(offer);
    }

    static void send(void *data, ext_data_control_source_v1 *, const char *mime, int fd)
    {
        // Each paste starts at byte zero. Bound stalls and tolerate a client
        // closing its pipe early without losing ownership of the screenshot.
        QByteArrayView bytes(static_cast<Clipboard *>(data)->png);
        if (!strcmp(mime, "image/png") && fcntl(fd, F_SETFL, O_NONBLOCK) == 0) {
            while (!bytes.isEmpty()) {
                const ssize_t n = write(fd, bytes.data(), bytes.size());
                if (n > 0)
                    bytes.slice(n);
                else if (n < 0 && errno == EAGAIN) {
                    pollfd sink{fd, POLLOUT, 0};
                    if (poll(&sink, 1, 4000) <= 0)
                        break;
                } else if (n == 0 || errno != EINTR)
                    break;
            }
        }
        close(fd);
    }
};
} // namespace

// A separate, windowless Wayland client owns the PNG until it is replaced.
// Data control works without a focused surface or a keyboard event serial.
int offerClipboard()
{
    std::signal(SIGPIPE, SIG_IGN);
    Clipboard clipboard;
    QFile input;
    if (!input.open(STDIN_FILENO, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle))
        return 1;
    clipboard.png = input.readAll();
    if (clipboard.png.isEmpty() || clipboard.png.size() != input.size())
        return 1;
    input.close();

    auto *display = wl_display_connect(nullptr);
    if (!display)
        return 1;
    auto *registry = wl_display_get_registry(display);
    static const wl_registry_listener globals{Clipboard::global, [](void *, wl_registry *, uint32_t) {}};
    wl_registry_add_listener(registry, &globals, &clipboard);
    if (wl_display_roundtrip(display) < 0 || !clipboard.seat || !clipboard.manager)
        return 1;
    auto *device = ext_data_control_manager_v1_get_data_device(clipboard.manager, clipboard.seat);
    static const ext_data_control_device_v1_listener deviceEvents{
        [](void *, ext_data_control_device_v1 *, ext_data_control_offer_v1 *) {}, Clipboard::discard,
        [](void *ctx, ext_data_control_device_v1 *) { static_cast<Clipboard *>(ctx)->active = false; },
        Clipboard::discard};
    ext_data_control_device_v1_add_listener(device, &deviceEvents, &clipboard);
    auto *source = ext_data_control_manager_v1_create_data_source(clipboard.manager);
    static const ext_data_control_source_v1_listener sourceEvents{
        Clipboard::send,
        [](void *ctx, ext_data_control_source_v1 *) { static_cast<Clipboard *>(ctx)->active = false; }};
    ext_data_control_source_v1_add_listener(source, &sourceEvents, &clipboard);
    ext_data_control_source_v1_offer(source, "image/png");
    ext_data_control_device_v1_set_selection(device, source);
    if (wl_display_roundtrip(display) < 0 || !clipboard.active || write(STDOUT_FILENO, "1", 1) != 1)
        return 1;
    close(STDOUT_FILENO);
    while (clipboard.active && wl_display_dispatch(display) >= 0) {
    }
    wl_display_disconnect(display);
    return 0;
}
