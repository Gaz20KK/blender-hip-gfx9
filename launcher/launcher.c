#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

static void trim_crlf(char *s) {
  size_t n = strlen(s);
  while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ' || s[n - 1] == '\t')) {
    s[--n] = '\0';
  }
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmdLine, int nCmdShow) {
  (void)hInst;
  (void)hPrev;

  char exe_dir[MAX_PATH];
  if (GetModuleFileNameA(NULL, exe_dir, MAX_PATH) == 0) {
    return 1;
  }
  char *slash = strrchr(exe_dir, '\\');
  if (slash) {
    *slash = '\0';
  }

  /* prepend shim directory to PATH for child blender process */
  char old_path[32768];
  DWORD len = GetEnvironmentVariableA("PATH", old_path, sizeof(old_path));
  char new_path[32768];
  if (len > 0 && len < sizeof(old_path)) {
    snprintf(new_path, sizeof(new_path), "%s;%s", exe_dir, old_path);
  } else {
    snprintf(new_path, sizeof(new_path), "%s", exe_dir);
  }
  SetEnvironmentVariableA("PATH", new_path);

  /* read blender executable path from blender_path.txt */
  char cfg_path[MAX_PATH];
  snprintf(cfg_path, sizeof(cfg_path), "%s\\blender_path.txt", exe_dir);
  char blender_exe[MAX_PATH] = "C:\\Program Files\\Blender Foundation\\Blender 5.1\\blender.exe";

  FILE *f = fopen(cfg_path, "r");
  if (f) {
    if (fgets(blender_exe, sizeof(blender_exe), f)) {
      trim_crlf(blender_exe);
    }
    fclose(f);
  }

  if (GetFileAttributesA(blender_exe) == INVALID_FILE_ATTRIBUTES) {
    char msg[MAX_PATH + 128];
    snprintf(msg, sizeof(msg), "Blender executable not found:\n%s\n\nPlease re-run install.cmd.", blender_exe);
    MessageBoxA(NULL, msg, "Blender HIP GFX9", MB_ICONERROR | MB_OK);
    return 1;
  }

  char cmd_line[32768];
  if (lpCmdLine && lpCmdLine[0] != '\0') {
    snprintf(cmd_line, sizeof(cmd_line), "\"%s\" %s", blender_exe, lpCmdLine);
  } else {
    snprintf(cmd_line, sizeof(cmd_line), "\"%s\"", blender_exe);
  }

  STARTUPINFOA si;
  PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESHOWWINDOW;
  si.wShowWindow = (WORD)nCmdShow;
  ZeroMemory(&pi, sizeof(pi));

  if (!CreateProcessA(NULL, cmd_line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
    MessageBoxA(NULL, "Failed to launch Blender.", "Blender HIP GFX9", MB_ICONERROR | MB_OK);
    return 1;
  }

  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);
  return 0;
}
