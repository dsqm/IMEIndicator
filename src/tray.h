/* 托盘图标登记（先挂载、已存在则刷新），不依赖窗口/全局状态，便于单元测试。 */
#ifndef TRAY_H
#define TRAY_H

#include <windows.h>

/* 返回 TRUE 表示成功；dwMessage 为 NIM_ADD 或 NIM_MODIFY。 */
typedef BOOL (*TrayNotifyFn)(void* ctx, UINT dwMessage);

typedef enum {
    TRAY_REG_FAILED = 0,   /* ADD 与 MODIFY 都失败 */
    TRAY_REG_ADDED,        /* ADD 成功：通知区原先没有这个图标 */
    TRAY_REG_MODIFIED      /* ADD 失败但 MODIFY 成功：图标已存在，已刷新 */
} TrayRegResult;

/* 把图标挂到通知区；若已经存在则改为刷新。
   TaskbarCreated 不只在 explorer 重启时广播：Windows 10 起主屏 DPI 变化、
   RDP（mstsc）接管现有会话时也会广播，但通知区图标并未被清掉。此时
   NIM_ADD 会因图标已存在而失败（实测 E_FAIL），不能当成注册失败；改用
   NIM_MODIFY 刷新图标与提示即可。explorer 真重启时 NIM_ADD 直接成功。

   addErr / modifyErr 可为 NULL，返回时写入对应调用的 LastError（成功为 0）。
   只有返回值 TRAY_REG_FAILED 才表示两种方式都没成功。 */
TrayRegResult TrayRegister(TrayNotifyFn notify, void* ctx,
                           DWORD* addErr, DWORD* modifyErr);

#endif
