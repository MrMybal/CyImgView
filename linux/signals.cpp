#include "signals.h"
#include <QSocketNotifier>
#include <QWidget>
#include <cerrno>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
namespace cyimg {
namespace {
int closePipe[2] = {-1, -1};
void requestClose(int) {
    int saved = errno;
    char value = 1;
    if (closePipe[1] >= 0) {
        auto ignored = ::write(closePipe[1], &value, 1);
        (void)ignored;
    }
    errno = saved;
}
} // namespace
void installCloseSignals(QWidget *window) {
    if (::pipe2(closePipe, O_NONBLOCK | O_CLOEXEC))
        return;
    auto *notifier = new QSocketNotifier(closePipe[0], QSocketNotifier::Read, window);
    QObject::connect(notifier, &QSocketNotifier::activated, window, [window] {
        char data[32];
        while (::read(closePipe[0], data, sizeof(data)) > 0) {
        }
        window->close();
    });
    struct sigaction action{};
    action.sa_handler = requestClose;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);
}
} // namespace cyimg
