#include "tray.h"
#include <shellapi.h>   /* NIM_ADD / NIM_MODIFY */

TrayRegResult TrayRegister(TrayNotifyFn notify, void* ctx,
                           DWORD* addErr, DWORD* modifyErr) {
    if (addErr) *addErr = 0;
    if (modifyErr) *modifyErr = 0;
    if (!notify) return TRAY_REG_FAILED;

    /* 先 NIM_ADD：explorer 重启后通知区为空，这一步直接挂上。
       清零 LastError：Shell_NotifyIcon 失败时不一定写 LastError，避免把
       上一次调用的错误码当成这次的结果。 */
    SetLastError(0);
    if (notify(ctx, NIM_ADD)) return TRAY_REG_ADDED;
    DWORD eAdd = GetLastError();
    if (addErr) *addErr = eAdd;

    /* RDP 接管 / 主屏 DPI 变化触发的 TaskbarCreated：图标仍被 shell 保留，
       NIM_ADD 失败。此时 NIM_MODIFY 成功就说明图标还在，刷新即可。 */
    SetLastError(0);
    if (notify(ctx, NIM_MODIFY)) return TRAY_REG_MODIFIED;
    if (modifyErr) *modifyErr = GetLastError();
    return TRAY_REG_FAILED;
}
