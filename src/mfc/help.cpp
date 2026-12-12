// WinHelp: open the HTML help (converted from Decker.rtf) in the browser.
#include "mfc.h"
#include "shim_internal.h"

#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

void shim_OpenHelp(DWORD context) {
    CString file = shim::ResolvePath("help/index.html");
    if (access(file, R_OK) != 0) {
        shim_MessageBox(ShimApp::Active(), "The help file is not installed.", "Decker", MB_OK | MB_ICONINFORMATION);
        return;
    }
    CString url = CString("file://") + file;
    if (context) {
        CString a;
        a.Format("#ctx-%u", (unsigned)context);
        url += a;
    }
    const char *argv[] = {"xdg-open", url, nullptr};
    signal(SIGCHLD, SIG_IGN); // let the kernel reap xdg-open
    pid_t pid;
    posix_spawnp(&pid, "xdg-open", nullptr, nullptr, (char *const *)argv, environ);
}

void CWinApp::OnHelp() { shim_OpenHelp(0); }

BOOL WinHelp(HWND, LPCTSTR, UINT cmd, DWORD data) {
    if (cmd == HELP_QUIT) return TRUE;
    shim_OpenHelp(cmd == HELP_CONTEXT ? data : 0);
    return TRUE;
}
