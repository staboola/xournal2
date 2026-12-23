#include "NewWindowLauncher.h"

#include <gio/gio.h>  // for GSubprocessLauncher

#include "util/PathUtil.h"           // for getExePath, GFilename
#include "util/PlaceholderString.h"  // for PlaceholderString
#include "util/XojMsgBox.h"          // for XojMsgBox
#include "util/i18n.h"               // for _F, FS
#include "util/raii/GLibGuards.h"    // for GErrorGuard
#include "util/raii/GObjectSPtr.h"   // for GObjectSPtr

namespace xoj {

auto getNewInstanceExecutable() -> fs::path {
    // Inside an AppImage, the executable lives in a mount point that disappears when this process exits
    if (const char* appImage = g_getenv("APPIMAGE"); appImage && *appImage) {
        return Util::fromGFilename(appImage);
    }

#ifdef _WIN32
    constexpr auto EXE_SUFFIX = ".exe";
#else
    constexpr auto EXE_SUFFIX = "";
#endif
    const fs::path dir = Util::getExePath();
    fs::path wrapper = dir / (std::string("xournalpp-wrapper") + EXE_SUFFIX);
    if (std::error_code ec; fs::exists(wrapper, ec)) {
        return wrapper;
    }
    return dir / (std::string("xournalpp") + EXE_SUFFIX);
}

auto launchNewInstance(const std::vector<std::string>& extraArgs, GtkWindow* parentForErrors) -> bool {
    const Util::GFilename exe(getNewInstanceExecutable());

    std::vector<const char*> argv;
    argv.reserve(extraArgs.size() + 2);
    argv.emplace_back(exe.c_str());
    for (const auto& arg: extraArgs) {
        argv.emplace_back(arg.c_str());
    }
    argv.emplace_back(nullptr);

    xoj::util::GObjectSPtr<GSubprocessLauncher> launcher(g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE),
                                                         xoj::util::adopt);
    xoj::util::GErrorGuard err;
    // We do not wait for the new process: drop our reference to it right away
    xoj::util::GObjectSPtr<GSubprocess> process(
            g_subprocess_launcher_spawnv(launcher.get(), argv.data(), xoj::util::out_ptr(err)), xoj::util::adopt);

    if (err) {
        XojMsgBox::showErrorToUser(parentForErrors, FS(_F("Could not open a new window: {1}") % err->message));
        return false;
    }
    g_message("Started a new window: %s", exe.c_str());
    return true;
}

}  // namespace xoj
