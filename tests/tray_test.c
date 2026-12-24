/* tray_test.c —— 托盘图标登记回退逻辑的单元测试（控制台程序）
 *
 * 用假的 notify 回调模拟 Shell_NotifyIconW，不依赖真实通知区：
 *   1. 图标不在：NIM_ADD 成功即可，不再调 NIM_MODIFY
 *   2. RDP / DPI 广播：图标已存在，NIM_ADD 失败（E_FAIL），NIM_MODIFY 成功 -> MODIFIED
 *   3. explorer 重启中：两次都失败 -> FAILED，两个错误码都保留
 *   4. ADD 超时但图标其实在：MODIFY 成功 -> MODIFIED
 *   5. 参数边界：notify 为空、错误码指针为空都不崩
 */
#include "../src/tray.h"
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#include <fcntl.h>
#include <io.h>

static int g_fail = 0;
static int g_pass = 0;

/* 重复 NIM_ADD 的实测返回码（E_FAIL，HRESULT 有符号长整型，按 DWORD 保存） */
static const DWORD DUP_ADD_ERR = 0x80004005u;

#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; } \
    else { g_fail++; wprintf(L"  [FAIL] %s (line %d)\n", msg, __LINE__); } \
} while (0)

typedef struct {
    BOOL  addOk;
    BOOL  modifyOk;
    DWORD addErr;
    DWORD modifyErr;
    int   addCalls;
    int   modifyCalls;
    UINT  order[2];
    int   orderLen;
} Fake;

static BOOL FakeNotify(void* ctx, UINT msg) {
    Fake* f = (Fake*)ctx;
    if (f->orderLen < 2) f->order[f->orderLen++] = msg;
    if (msg == NIM_ADD) {
        f->addCalls++;
        if (f->addOk) { SetLastError(0); return TRUE; }
        SetLastError(f->addErr);
        return FALSE;
    }
    if (msg == NIM_MODIFY) {
        f->modifyCalls++;
        if (f->modifyOk) { SetLastError(0); return TRUE; }
        SetLastError(f->modifyErr);
        return FALSE;
    }
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}

static void TestAddNew(void) {
    wprintf(L"[1] 图标不在：ADD 成功\n");
    Fake f = { TRUE, FALSE, 0, DUP_ADD_ERR, 0, 0, {0}, 0 };
    DWORD ae = 99, me = 99;
    TrayRegResult r = TrayRegister(FakeNotify, &f, &ae, &me);
    CHECK(r == TRAY_REG_ADDED, L"返回 ADDED");
    CHECK(f.addCalls == 1 && f.modifyCalls == 0, L"只调一次 ADD，不调 MODIFY");
    CHECK(ae == 0 && me == 0, L"成功时错误码清零");
}

static void TestExistingAfterRdp(void) {
    wprintf(L"[2] RDP/DPI 广播：ADD 失败、MODIFY 成功\n");
    Fake f = { FALSE, TRUE, DUP_ADD_ERR, 0, 0, 0, {0}, 0 };
    DWORD ae = 0, me = 99;
    TrayRegResult r = TrayRegister(FakeNotify, &f, &ae, &me);
    CHECK(r == TRAY_REG_MODIFIED, L"返回 MODIFIED（图标仍在，不能报注册失败）");
    CHECK(f.addCalls == 1 && f.modifyCalls == 1, L"ADD 一次后回退 MODIFY 一次");
    CHECK(f.orderLen == 2 && f.order[0] == NIM_ADD && f.order[1] == NIM_MODIFY,
          L"顺序为 ADD -> MODIFY");
    CHECK(ae == DUP_ADD_ERR, L"保留 ADD 的失败码供日志诊断");
    CHECK(me == 0, L"MODIFY 成功无错误码");
}

static void TestBothFail(void) {
    wprintf(L"[3] ADD 与 MODIFY 都失败\n");
    Fake f = { FALSE, FALSE, ERROR_ACCESS_DENIED, DUP_ADD_ERR, 0, 0, {0}, 0 };
    DWORD ae = 0, me = 0;
    TrayRegResult r = TrayRegister(FakeNotify, &f, &ae, &me);
    CHECK(r == TRAY_REG_FAILED, L"返回 FAILED");
    CHECK(f.addCalls == 1 && f.modifyCalls == 1, L"两种方式各试一次");
    CHECK(ae == ERROR_ACCESS_DENIED && me == DUP_ADD_ERR, L"两个错误码分别保留");
}

static void TestAddTimeoutButPresent(void) {
    wprintf(L"[4] ADD 超时但图标其实仍在：MODIFY 成功\n");
    Fake f = { FALSE, TRUE, ERROR_TIMEOUT, 0, 0, 0, {0}, 0 };
    DWORD ae = 0, me = 99;
    TrayRegResult r = TrayRegister(FakeNotify, &f, &ae, &me);
    CHECK(r == TRAY_REG_MODIFIED, L"返回 MODIFIED");
    CHECK(ae == ERROR_TIMEOUT && me == 0, L"错误码符合各自调用结果");
}

static void TestNullArgs(void) {
    wprintf(L"[5] 空回调与空错误码指针\n");
    DWORD ae = 99, me = 99;
    CHECK(TrayRegister(NULL, NULL, &ae, &me) == TRAY_REG_FAILED, L"空回调返回 FAILED");
    CHECK(ae == 0 && me == 0, L"空回调时错误码清零");

    Fake f = { FALSE, FALSE, ERROR_ACCESS_DENIED, DUP_ADD_ERR, 0, 0, {0}, 0 };
    CHECK(TrayRegister(FakeNotify, &f, NULL, NULL) == TRAY_REG_FAILED, L"错误码指针为空不崩");

    Fake g = { TRUE, FALSE, 0, DUP_ADD_ERR, 0, 0, {0}, 0 };
    CHECK(TrayRegister(FakeNotify, &g, NULL, NULL) == TRAY_REG_ADDED, L"成功路径错误码指针为空不崩");
}

int wmain(void) {
    SetConsoleOutputCP(CP_UTF8);
    _setmode(_fileno(stdout), _O_U8TEXT);

    TestAddNew();
    TestExistingAfterRdp();
    TestBothFail();
    TestAddTimeoutButPresent();
    TestNullArgs();

    wprintf(L"\n%d passed, %d failed\n", g_pass, g_fail);
    if (g_fail) { wprintf(L"=== FAILED ===\n"); return 1; }
    wprintf(L"=== OK ===\n");
    return 0;
}
