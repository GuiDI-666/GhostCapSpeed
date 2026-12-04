#include "SettingsWindow.h"

#include "Offsets.h"
#include "PacketData.h"
#include "RuntimeSettings.h"
#include <windowsx.h>
#include <cstdio>

extern HMODULE g_hModule;

namespace
{
    constexpr wchar_t kWindowClassName[] = L"GhostCapSpeed.SettingsWindow";

    // Control IDs (preserve existing IDs for compatibility)
    constexpr int kNickNameId = 1001;
    constexpr int kApplyNickNameId = 1002;
    constexpr int kOtherItemId = 1003;
    constexpr int kAddOtherItemId = 1004;
    constexpr int kCarItemId = 1005;
    constexpr int kAddCarItemId = 1006;
    constexpr int kSpeed227Id = 1007;
    constexpr int kStatusId = 1009;
    constexpr int kGemSwitchId = 1011;

    constexpr int kOtherItemHintId = 1101;
    constexpr int kCarItemHintId = 1102;
    constexpr int kSpeed227HintId = 1103;
    constexpr int kGemSwitchHintId = 1105;
    constexpr int kOtherCountId = 1110;
    constexpr int kCarCountId = 1111;

    constexpr int kToggleWindowHotkeyId = 1201;
    constexpr UINT_PTR kHomeKeyTimerId = 1202;
    constexpr UINT kShutdownWindowMessage = WM_APP + 1;

    constexpr int kClientWidthLogical = 560;
    constexpr int kClientHeightLogical = 486;

    // Palette — Modern Fluent Light Surface + Deep Slate Header
    constexpr COLORREF kHeaderBg = RGB(22, 32, 48);
    constexpr COLORREF kHeaderAccentBg = RGB(35, 52, 78);
    constexpr COLORREF kHeaderAccentBorder = RGB(56, 78, 110);
    constexpr COLORREF kHeaderTitleText = RGB(248, 250, 252);
    constexpr COLORREF kHeaderSubText = RGB(148, 163, 184);

    constexpr COLORREF kWindowBg = RGB(241, 245, 249);
    constexpr COLORREF kCardBg = RGB(255, 255, 255);
    constexpr COLORREF kCardBorder = RGB(220, 227, 236);
    constexpr COLORREF kDividerColor = RGB(236, 240, 245);

    constexpr COLORREF kTextPrimary = RGB(15, 23, 42);
    constexpr COLORREF kTextSecondary = RGB(100, 116, 139);
    constexpr COLORREF kBadgeText = RGB(37, 99, 235);

    constexpr COLORREF kPrimaryNormal = RGB(37, 99, 235);
    constexpr COLORREF kPrimaryHover = RGB(29, 78, 216);
    constexpr COLORREF kPrimaryPressed = RGB(30, 64, 175);

    constexpr COLORREF kToggleOffBg = RGB(203, 213, 225);
    constexpr COLORREF kToggleOffHoverBg = RGB(180, 193, 210);
    constexpr COLORREF kToggleOnBg = RGB(37, 99, 235);
    constexpr COLORREF kToggleOnHoverBg = RGB(29, 78, 216);
    constexpr COLORREF kToggleThumb = RGB(255, 255, 255);

    constexpr COLORREF kFooterBg = RGB(248, 250, 252);
    constexpr COLORREF kFooterBorder = RGB(226, 232, 240);

    constexpr COLORREF kToneInfoDot = RGB(59, 130, 246);
    constexpr COLORREF kToneInfoText = RGB(71, 85, 105);
    constexpr COLORREF kToneSuccessDot = RGB(34, 197, 94);
    constexpr COLORREF kToneSuccessText = RGB(21, 128, 61);
    constexpr COLORREF kToneWarnDot = RGB(245, 158, 11);
    constexpr COLORREF kToneWarnText = RGB(180, 83, 9);
    constexpr COLORREF kToneErrorDot = RGB(239, 68, 68);
    constexpr COLORREF kToneErrorText = RGB(185, 28, 28);

    constexpr wchar_t kSubclassedOrigProcProp[] = L"GhostCapSpeed.OrigProc";
    constexpr wchar_t kSubclassedActionIdProp[] = L"GhostCapSpeed.ActionId";

    enum class StatusTone
    {
        Info,
        Success,
        Warning,
        Error
    };

    struct UiResources
    {
        UINT dpi{ 96 };
        HFONT headerTitleFont{};
        HFONT headerBadgeFont{};
        HFONT sectionFont{};
        HFONT normalFont{};
        HFONT hintFont{};
        HFONT buttonFont{};

        HBRUSH windowBrush{};
        HBRUSH cardBrush{};
        HBRUSH footerBrush{};
        HPEN borderPen{};
        HPEN dividerPen{};

        int hoveredControlId{ 0 };
        bool speed227Checked{ false };
        bool gemSwitchChecked{ false };
        bool homeKeyDown{ false };

        StatusTone statusTone{ StatusTone::Info };
        std::wstring statusText{ L"就绪 · 按 Home 键可随时隐藏或呼出窗口" };

        RECT card1Rect{};
        RECT card2Rect{};
        RECT card3Rect{};
        int headerHeight{ 56 };
        int footerTop{ 450 };
        int card2DividerY{ 0 };
        int card3DividerY{ 0 };

        int S(int px) const noexcept { return MulDiv(px, static_cast<int>(dpi), 96); }
    };

    UINT QueryWindowDpi(HWND hwnd)
    {
        using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
        if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
            auto fn = reinterpret_cast<GetDpiForWindowFn>(
                GetProcAddress(user32, "GetDpiForWindow"));
            if (fn != nullptr && hwnd != nullptr) {
                const UINT dpi = fn(hwnd);
                if (dpi >= 96) return dpi;
            }
        }
        HDC dc = GetDC(hwnd);
        const int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96;
        if (dc) ReleaseDC(hwnd, dc);
        return dpi >= 96 ? static_cast<UINT>(dpi) : 96u;
    }

    void ApplyModernWindowFrame(HWND hwnd)
    {
        HMODULE dwm = GetModuleHandleW(L"dwmapi.dll");
        if (dwm == nullptr) {
            dwm = LoadLibraryW(L"dwmapi.dll");
        }
        if (dwm == nullptr) return;

        using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        auto setAttr = reinterpret_cast<DwmSetWindowAttributeFn>(
            GetProcAddress(dwm, "DwmSetWindowAttribute"));
        if (setAttr == nullptr) return;

        // DWMWA_WINDOW_CORNER_PREFERENCE (33) = DWMWCP_ROUND (2)
        const DWORD cornerPref = 2;
        setAttr(hwnd, 33, &cornerPref, sizeof(cornerPref));

        // Match title bar to deep slate header on Windows 11
        const COLORREF captionColor = kHeaderBg;
        const COLORREF captionText = kHeaderTitleText;
        setAttr(hwnd, 35, &captionColor, sizeof(captionColor));
        setAttr(hwnd, 36, &captionText, sizeof(captionText));
    }

    HFONT CreateUiFont(int logicalHeight, UINT dpi, int weight = FW_NORMAL)
    {
        const int scaledHeight = -MulDiv(logicalHeight, static_cast<int>(dpi), 96);
        return CreateFontW(scaledHeight, 0, 0, 0, weight, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
            L"Microsoft YaHei UI");
    }

    std::string WideToUtf8(const std::wstring& value)
    {
        if (value.empty()) return {};
        const int size = WideCharToMultiByte(CP_UTF8, 0, value.data(),
            static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
        if (size <= 0) return {};
        std::string result(static_cast<size_t>(size), '\0');
        WideCharToMultiByte(CP_UTF8, 0, value.data(),
            static_cast<int>(value.size()), result.data(), size,
            nullptr, nullptr);
        return result;
    }

    std::wstring Utf8ToWide(const std::string& value)
    {
        if (value.empty()) return {};
        const int size = MultiByteToWideChar(CP_UTF8, 0, value.data(),
            static_cast<int>(value.size()), nullptr, 0);
        if (size <= 0) return {};
        std::wstring result(static_cast<size_t>(size), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, value.data(),
            static_cast<int>(value.size()), result.data(), size);
        return result;
    }

    std::wstring GetControlText(HWND hwnd, int id)
    {
        const HWND control = GetDlgItem(hwnd, id);
        if (control == nullptr) return {};
        const int length = GetWindowTextLengthW(control);
        if (length <= 0) return {};
        std::wstring value(static_cast<size_t>(length) + 1, L'\0');
        GetWindowTextW(control, value.data(), length + 1);
        value.resize(static_cast<size_t>(length));
        return value;
    }

    LRESULT CALLBACK InteractiveButtonSubclassProc(HWND ctrl, UINT msg,
        WPARAM wParam, LPARAM lParam)
    {
        auto origProc = reinterpret_cast<WNDPROC>(
            GetPropW(ctrl, kSubclassedOrigProcProp));
        HWND parent = GetParent(ctrl);
        auto* resources = parent
            ? reinterpret_cast<UiResources*>(GetWindowLongPtrW(parent, GWLP_USERDATA))
            : nullptr;

        if (msg == WM_MOUSEMOVE) {
            if (resources != nullptr) {
                const int ctrlId = GetDlgCtrlID(ctrl);
                if (resources->hoveredControlId != ctrlId) {
                    resources->hoveredControlId = ctrlId;
                    TRACKMOUSEEVENT tme{};
                    tme.cbSize = sizeof(tme);
                    tme.dwFlags = TME_LEAVE;
                    tme.hwndTrack = ctrl;
                    TrackMouseEvent(&tme);
                    InvalidateRect(ctrl, nullptr, FALSE);
                }
            }
        }
        else if (msg == WM_MOUSELEAVE) {
            if (resources != nullptr && resources->hoveredControlId == GetDlgCtrlID(ctrl)) {
                resources->hoveredControlId = 0;
                InvalidateRect(ctrl, nullptr, FALSE);
            }
        }
        else if (msg == WM_SETCURSOR) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        else if (msg == WM_NCDESTROY) {
            RemovePropW(ctrl, kSubclassedOrigProcProp);
            if (origProc) {
                SetWindowLongPtrW(ctrl, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(origProc));
            }
        }

        return origProc ? CallWindowProcW(origProc, ctrl, msg, wParam, lParam)
                        : DefWindowProcW(ctrl, msg, wParam, lParam);
    }

    LRESULT CALLBACK EnterSubmitEditSubclassProc(HWND edit, UINT msg,
        WPARAM wParam, LPARAM lParam)
    {
        auto origProc = reinterpret_cast<WNDPROC>(
            GetPropW(edit, kSubclassedOrigProcProp));

        if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
            const int actionId = static_cast<int>(
                reinterpret_cast<INT_PTR>(GetPropW(edit, kSubclassedActionIdProp)));
            HWND parent = GetParent(edit);
            if (parent != nullptr && actionId != 0) {
                SendMessageW(parent, WM_COMMAND,
                    MAKEWPARAM(actionId, BN_CLICKED),
                    reinterpret_cast<LPARAM>(GetDlgItem(parent, actionId)));
                return 0;
            }
        }
        else if (msg == WM_CHAR && wParam == VK_RETURN) {
            // Suppress system beep on Enter
            return 0;
        }
        else if (msg == WM_NCDESTROY) {
            RemovePropW(edit, kSubclassedOrigProcProp);
            RemovePropW(edit, kSubclassedActionIdProp);
            if (origProc) {
                SetWindowLongPtrW(edit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(origProc));
            }
        }

        return origProc ? CallWindowProcW(origProc, edit, msg, wParam, lParam)
                        : DefWindowProcW(edit, msg, wParam, lParam);
    }

    void SubclassInteractiveButton(HWND button)
    {
        if (button == nullptr) return;
        LONG_PTR orig = SetWindowLongPtrW(button, GWLP_WNDPROC,
            reinterpret_cast<LONG_PTR>(&InteractiveButtonSubclassProc));
        if (orig != 0) {
            SetPropW(button, kSubclassedOrigProcProp, reinterpret_cast<HANDLE>(orig));
        }
    }

    void SubclassEditEnterAction(HWND edit, int actionButtonId)
    {
        if (edit == nullptr) return;
        LONG_PTR orig = SetWindowLongPtrW(edit, GWLP_WNDPROC,
            reinterpret_cast<LONG_PTR>(&EnterSubmitEditSubclassProc));
        if (orig != 0) {
            SetPropW(edit, kSubclassedOrigProcProp, reinterpret_cast<HANDLE>(orig));
            SetPropW(edit, kSubclassedActionIdProp,
                reinterpret_cast<HANDLE>(static_cast<INT_PTR>(actionButtonId)));
        }
    }

    HWND AddLabel(HWND parent, int id, const wchar_t* text, int x, int y,
        int width, int height, HFONT font, DWORD extraStyle = SS_LEFT)
    {
        HWND label = CreateWindowExW(0, L"STATIC", text,
            WS_CHILD | WS_VISIBLE | extraStyle, x, y, width, height, parent,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_hModule,
            nullptr);
        if (label) {
            SendMessageW(label, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        }
        return label;
    }

    HWND AddEdit(HWND parent, int id, int x, int y, int width, int height,
        HFONT font, const wchar_t* cueText, int enterActionId)
    {
        HWND edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
            x, y, width, height, parent,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
            g_hModule, nullptr);
        if (edit) {
            SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            if (cueText && *cueText) {
                // EM_SETCUEBANNER = 0x1501 (works without commctrl.h)
                SendMessageW(edit, 0x1501, TRUE, reinterpret_cast<LPARAM>(cueText));
            }
            SubclassEditEnterAction(edit, enterActionId);
        }
        return edit;
    }

    HWND AddActionButton(HWND parent, int id, const wchar_t* text,
        int x, int y, int width, int height, HFONT font)
    {
        HWND button = CreateWindowExW(0, L"BUTTON", text,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            x, y, width, height, parent,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
            g_hModule, nullptr);
        if (button) {
            SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            SubclassInteractiveButton(button);
        }
        return button;
    }

    HWND AddToggleSwitch(HWND parent, int id, int x, int y, int width, int height)
    {
        HWND toggle = CreateWindowExW(0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            x, y, width, height, parent,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
            g_hModule, nullptr);
        if (toggle) {
            SubclassInteractiveButton(toggle);
        }
        return toggle;
    }

    void UpdateItemCountBadges(HWND hwnd)
    {
        size_t otherCount = 0;
        size_t carCount = 0;
        {
            std::lock_guard<std::mutex> lock(PacketData::profileDataMutex);
            otherCount = PacketData::itemDatas.size();
            carCount = PacketData::carDatas.size();
        }

        wchar_t buf[64]{};
        if (HWND ctrl = GetDlgItem(hwnd, kOtherCountId)) {
            swprintf_s(buf, L"已记忆 %zu 项", otherCount);
            SetWindowTextW(ctrl, buf);
        }
        if (HWND ctrl = GetDlgItem(hwnd, kCarCountId)) {
            swprintf_s(buf, L"已记忆 %zu 项", carCount);
            SetWindowTextW(ctrl, buf);
        }
    }

    void SetStatus(HWND hwnd, const wchar_t* text, StatusTone tone = StatusTone::Info)
    {
        auto* resources = reinterpret_cast<UiResources*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (resources == nullptr) return;

        resources->statusTone = tone;
        resources->statusText = text ? text : L"";

        RECT client{};
        GetClientRect(hwnd, &client);
        RECT footerRect{ 0, resources->footerTop, client.right, client.bottom };
        InvalidateRect(hwnd, &footerRect, FALSE);
        UpdateWindow(hwnd);
    }

    void FillRoundRectColor(HDC dc, const RECT& r, int radius,
        COLORREF fillColor, COLORREF borderColor)
    {
        HBRUSH brush = CreateSolidBrush(fillColor);
        HPEN pen = CreatePen(PS_SOLID, 1, borderColor);
        HGDIOBJ oldBrush = SelectObject(dc, brush);
        HGDIOBJ oldPen = SelectObject(dc, pen);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(brush);
        DeleteObject(pen);
    }

    void DrawActionButton(const DRAWITEMSTRUCT& draw, const UiResources* resources)
    {
        const RECT rect = draw.rcItem;
        const bool pressed = (draw.itemState & ODS_SELECTED) != 0;
        const bool focused = (draw.itemState & ODS_FOCUS) != 0;
        const bool hovered = resources != nullptr &&
            resources->hoveredControlId == static_cast<int>(draw.CtlID);

        // Paint parent card background underneath rounded corners
        if (resources && resources->cardBrush) {
            FillRect(draw.hDC, &rect, resources->cardBrush);
        }

        const COLORREF fill = pressed ? kPrimaryPressed
            : (hovered ? kPrimaryHover : kPrimaryNormal);
        const COLORREF border = focused ? RGB(147, 197, 253) : fill;
        const int radius = resources ? resources->S(8) : 8;
        FillRoundRectColor(draw.hDC, rect, radius, fill, border);

        wchar_t text[64]{};
        GetWindowTextW(draw.hwndItem, text, 64);
        SetBkMode(draw.hDC, TRANSPARENT);
        SetTextColor(draw.hDC, RGB(255, 255, 255));
        const HFONT font = reinterpret_cast<HFONT>(
            SendMessageW(draw.hwndItem, WM_GETFONT, 0, 0));
        const HGDIOBJ oldFont = font ? SelectObject(draw.hDC, font) : nullptr;
        RECT textRect = rect;
        if (pressed) OffsetRect(&textRect, 0, 1);
        DrawTextW(draw.hDC, text, -1, &textRect,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (oldFont) SelectObject(draw.hDC, oldFont);
    }

    void DrawToggleSwitch(const DRAWITEMSTRUCT& draw, const UiResources* resources)
    {
        const RECT rect = draw.rcItem;
        if (resources && resources->cardBrush) {
            FillRect(draw.hDC, &rect, resources->cardBrush);
        }

        const bool isOn = (draw.CtlID == kSpeed227Id)
            ? (resources && resources->speed227Checked)
            : (resources && resources->gemSwitchChecked);
        const bool hovered = resources != nullptr &&
            resources->hoveredControlId == static_cast<int>(draw.CtlID);

        const int height = rect.bottom - rect.top;
        const COLORREF trackColor = isOn
            ? (hovered ? kToggleOnHoverBg : kToggleOnBg)
            : (hovered ? kToggleOffHoverBg : kToggleOffBg);

        // Pill track
        FillRoundRectColor(draw.hDC, rect, height, trackColor, trackColor);

        // Circular white thumb
        const int pad = resources ? (std::max)(2, resources->S(3)) : 3;
        const int thumbSize = (std::max)(8, height - pad * 2);
        const int thumbLeft = isOn
            ? (rect.right - pad - thumbSize)
            : (rect.left + pad);
        const int thumbTop = rect.top + (height - thumbSize) / 2;

        HBRUSH thumbBrush = CreateSolidBrush(kToggleThumb);
        HPEN thumbPen = CreatePen(PS_SOLID, 1, isOn ? kToggleOnHoverBg : RGB(186, 198, 212));
        HGDIOBJ oldBrush = SelectObject(draw.hDC, thumbBrush);
        HGDIOBJ oldPen = SelectObject(draw.hDC, thumbPen);
        Ellipse(draw.hDC, thumbLeft, thumbTop, thumbLeft + thumbSize, thumbTop + thumbSize);
        SelectObject(draw.hDC, oldBrush);
        SelectObject(draw.hDC, oldPen);
        DeleteObject(thumbBrush);
        DeleteObject(thumbPen);
    }

    void DrawWindowContent(HDC dc, const RECT& client, const UiResources* res)
    {
        if (res == nullptr) return;

        // 1. Main background
        FillRect(dc, &client, res->windowBrush);

        // 2. Top deep-slate header banner
        RECT headerRect{ 0, 0, client.right, res->headerHeight };
        HBRUSH headerBrush = CreateSolidBrush(kHeaderBg);
        FillRect(dc, &headerRect, headerBrush);
        DeleteObject(headerBrush);

        SetBkMode(dc, TRANSPARENT);
        // Header title
        HGDIOBJ oldFont = SelectObject(dc, res->headerTitleFont);
        SetTextColor(dc, kHeaderTitleText);
        RECT titleRect{ res->S(20), res->S(10), res->S(260), res->S(36) };
        DrawTextW(dc, L"GhostCapSpeed", -1, &titleRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        // Subtitle
        SelectObject(dc, res->headerBadgeFont);
        SetTextColor(dc, kHeaderSubText);
        RECT subRect{ res->S(20), res->S(34), res->S(290), res->S(50) };
        DrawTextW(dc, L"实时参数与背包道具配置", -1, &subRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        // Build pill badge
        wchar_t buildText[32]{};
        swprintf_s(buildText, L"Build %u", GameOffsets::kGameBuild);
        RECT buildPill{ client.right - res->S(224), res->S(16), client.right - res->S(136), res->S(40) };
        FillRoundRectColor(dc, buildPill, res->S(12), kHeaderAccentBg, kHeaderAccentBorder);
        SetTextColor(dc, RGB(147, 197, 253));
        DrawTextW(dc, buildText, -1, &buildPill, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // Hotkey pill badge
        RECT hotkeyPill{ client.right - res->S(128), res->S(16), client.right - res->S(18), res->S(40) };
        FillRoundRectColor(dc, hotkeyPill, res->S(12), kHeaderAccentBg, kHeaderAccentBorder);
        SetTextColor(dc, RGB(203, 213, 225));
        DrawTextW(dc, L"Home 显示/隐藏", -1, &hotkeyPill, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // 3. White rounded cards
        const int cardRadius = res->S(10);
        HGDIOBJ oldBrush = SelectObject(dc, res->cardBrush);
        HGDIOBJ oldPen = SelectObject(dc, res->borderPen);
        RoundRect(dc, res->card1Rect.left, res->card1Rect.top,
            res->card1Rect.right, res->card1Rect.bottom, cardRadius, cardRadius);
        RoundRect(dc, res->card2Rect.left, res->card2Rect.top,
            res->card2Rect.right, res->card2Rect.bottom, cardRadius, cardRadius);
        RoundRect(dc, res->card3Rect.left, res->card3Rect.top,
            res->card3Rect.right, res->card3Rect.bottom, cardRadius, cardRadius);

        // Subtle card dividers
        SelectObject(dc, res->dividerPen);
        const int divInset = res->S(16);
        MoveToEx(dc, res->card2Rect.left + divInset, res->card2DividerY, nullptr);
        LineTo(dc, res->card2Rect.right - divInset, res->card2DividerY);
        MoveToEx(dc, res->card3Rect.left + divInset, res->card3DividerY, nullptr);
        LineTo(dc, res->card3Rect.right - divInset, res->card3DividerY);

        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);

        // 4. Bottom semantic status footer
        RECT footerRect{ 0, res->footerTop, client.right, client.bottom };
        FillRect(dc, &footerRect, res->footerBrush);

        HPEN footerBorderPen = CreatePen(PS_SOLID, 1, kFooterBorder);
        oldPen = SelectObject(dc, footerBorderPen);
        MoveToEx(dc, 0, res->footerTop, nullptr);
        LineTo(dc, client.right, res->footerTop);
        SelectObject(dc, oldPen);
        DeleteObject(footerBorderPen);

        COLORREF dotColor = kToneInfoDot;
        COLORREF textColor = kToneInfoText;
        switch (res->statusTone) {
        case StatusTone::Success:
            dotColor = kToneSuccessDot;
            textColor = kToneSuccessText;
            break;
        case StatusTone::Warning:
            dotColor = kToneWarnDot;
            textColor = kToneWarnText;
            break;
        case StatusTone::Error:
            dotColor = kToneErrorDot;
            textColor = kToneErrorText;
            break;
        case StatusTone::Info:
        default:
            break;
        }

        const int dotSize = res->S(8);
        const int dotX = res->S(18);
        const int dotY = res->footerTop + ((client.bottom - res->footerTop) - dotSize) / 2;
        HBRUSH dotBrush = CreateSolidBrush(dotColor);
        HPEN dotPen = CreatePen(PS_SOLID, 1, dotColor);
        oldBrush = SelectObject(dc, dotBrush);
        oldPen = SelectObject(dc, dotPen);
        Ellipse(dc, dotX, dotY, dotX + dotSize, dotY + dotSize);
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(dotBrush);
        DeleteObject(dotPen);

        SelectObject(dc, res->hintFont);
        SetTextColor(dc, textColor);
        RECT statusRect{ dotX + dotSize + res->S(10), res->footerTop + res->S(1),
            client.right - res->S(16), client.bottom };
        DrawTextW(dc, res->statusText.c_str(), -1, &statusRect,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        SelectObject(dc, oldFont);
    }

    void ToggleWindowVisibility(HWND hwnd)
    {
        if (IsWindowVisible(hwnd)) {
            ShowWindow(hwnd, SW_HIDE);
            return;
        }

        ShowWindow(hwnd, SW_SHOWNORMAL);
        BringWindowToTop(hwnd);
        SetForegroundWindow(hwnd);
    }

    bool ParseItemId(HWND hwnd, int controlId, uint32_t& itemId)
    {
        std::wstring text = GetControlText(hwnd, controlId);
        const size_t first = text.find_first_not_of(L" \t\r\n");
        const size_t last = text.find_last_not_of(L" \t\r\n");
        if (first == std::wstring::npos) return false;
        text = text.substr(first, last - first + 1);
        try {
            size_t used = 0;
            const unsigned long value = std::stoul(text, &used, 0);
            if (used != text.size() || value == 0 || value > UINT32_MAX) {
                return false;
            }
            itemId = static_cast<uint32_t>(value);
            return true;
        }
        catch (...) { return false; }
    }

    void ShowAddResult(HWND hwnd, RuntimeSettings::AddResult result,
        uint32_t itemId, const wchar_t* itemType)
    {
        wchar_t msg[160]{};
        if (result == RuntimeSettings::AddResult::AlreadyExists) {
            swprintf_s(msg, L"%s ID %u 已在记忆列表中", itemType, itemId);
            SetStatus(hwnd, msg, StatusTone::Warning);
            return;
        }

        UpdateItemCountBadges(hwnd);
        const auto callResult = PacketData::CallItem168And529(itemId, 1);

        if (result == RuntimeSettings::AddResult::PersistFailed) {
            swprintf_s(msg, L"%s ID %u 已加入内存，但配置文件写入失败", itemType, itemId);
            SetStatus(hwnd, msg, StatusTone::Warning);
            return;
        }

        if (!callResult.ready) {
            swprintf_s(msg, L"%s ID %u 已保存配置，进入游戏大厅后自动生效", itemType, itemId);
            SetStatus(hwnd, msg, StatusTone::Info);
            return;
        }

        if (callResult.called168 && callResult.called529) {
            swprintf_s(msg, L"%s ID %u 已添加并实时下发到背包", itemType, itemId);
            SetStatus(hwnd, msg, StatusTone::Success);
            return;
        }

        swprintf_s(msg, L"%s ID %u 已保存（实时下发部分未响应，切频道后生效）", itemType, itemId);
        SetStatus(hwnd, msg, StatusTone::Warning);
    }
}

void SettingsWindow::Start()
{
    if (m_running.exchange(true)) return;
    m_thread = std::thread([this]() { ThreadProc(); });
}

void SettingsWindow::Stop()
{
    const bool wasRunning = m_running.exchange(false);
    if (wasRunning) {
        const HWND hwnd = m_hwnd.load(std::memory_order_acquire);
        if (hwnd != nullptr) {
            PostMessageW(hwnd, kShutdownWindowMessage, 0, 0);
        }
    }
    if (m_thread.joinable() &&
        m_thread.get_id() != std::this_thread::get_id()) {
        m_thread.join();
    }
    m_hwnd.store(nullptr, std::memory_order_release);
}

void SettingsWindow::ThreadProc()
{
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    windowClass.lpfnWndProc = &SettingsWindow::WindowProc;
    windowClass.hInstance = g_hModule;
    windowClass.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    windowClass.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    windowClass.hIconSm = windowClass.hIcon;
    windowClass.hbrBackground = nullptr;
    windowClass.lpszClassName = kWindowClassName;
    RegisterClassExW(&windowClass);

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
        WS_MINIMIZEBOX | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    const DWORD exStyle = WS_EX_APPWINDOW;

    const UINT initialDpi = QueryWindowDpi(nullptr);
    RECT desiredRect{
        0, 0,
        MulDiv(kClientWidthLogical, static_cast<int>(initialDpi), 96),
        MulDiv(kClientHeightLogical, static_cast<int>(initialDpi), 96)
    };
    AdjustWindowRectEx(&desiredRect, style, FALSE, exStyle);

    const int winWidth = desiredRect.right - desiredRect.left;
    const int winHeight = desiredRect.bottom - desiredRect.top;

    HWND hwnd = CreateWindowExW(
        exStyle,
        kWindowClassName, L"GhostCapSpeed 实时设置",
        style,
        CW_USEDEFAULT, CW_USEDEFAULT, winWidth, winHeight,
        nullptr, nullptr, g_hModule, this);
    if (hwnd == nullptr) {
        const DWORD error = GetLastError();
        wchar_t message[160]{};
        swprintf_s(message, L"设置窗口创建失败，错误代码：%lu", error);
        MessageBoxW(nullptr, message, L"GhostCapSpeed", MB_OK | MB_ICONERROR);
        m_running.store(false, std::memory_order_release);
        return;
    }

    ApplyModernWindowFrame(hwnd);
    m_hwnd.store(hwnd, std::memory_order_release);

    RECT workArea{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0)) {
        workArea.left = 0;
        workArea.top = 0;
        workArea.right = GetSystemMetrics(SM_CXSCREEN);
        workArea.bottom = GetSystemMetrics(SM_CYSCREEN);
    }
    const int x = workArea.left + ((workArea.right - workArea.left) - winWidth) / 2;
    const int y = workArea.top + ((workArea.bottom - workArea.top) - winHeight) / 2;

    ShowWindow(hwnd, SW_SHOWNORMAL);
    SetWindowPos(hwnd, HWND_TOP, x, y, 0, 0, SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(hwnd);
    UpdateWindow(hwnd);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    m_hwnd.store(nullptr, std::memory_order_release);
    m_running.store(false, std::memory_order_release);
    UnregisterClassW(kWindowClassName, g_hModule);
}

LRESULT CALLBACK SettingsWindow::WindowProc(HWND hwnd, UINT message,
    WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
    {
        auto* res = new UiResources{};
        res->dpi = QueryWindowDpi(hwnd);
        res->headerTitleFont = CreateUiFont(18, res->dpi, FW_SEMIBOLD);
        res->headerBadgeFont = CreateUiFont(12, res->dpi, FW_MEDIUM);
        res->sectionFont = CreateUiFont(14, res->dpi, FW_SEMIBOLD);
        res->normalFont = CreateUiFont(14, res->dpi, FW_NORMAL);
        res->hintFont = CreateUiFont(12, res->dpi, FW_NORMAL);
        res->buttonFont = CreateUiFont(13, res->dpi, FW_SEMIBOLD);

        res->windowBrush = CreateSolidBrush(kWindowBg);
        res->cardBrush = CreateSolidBrush(kCardBg);
        res->footerBrush = CreateSolidBrush(kFooterBg);
        res->borderPen = CreatePen(PS_SOLID, 1, kCardBorder);
        res->dividerPen = CreatePen(PS_SOLID, 1, kDividerColor);

        res->speed227Checked = PacketData::speed227.load(std::memory_order_acquire);
        res->gemSwitchChecked = PacketData::gemSwitch.load(std::memory_order_acquire);

        // Compute DPI-scaled layout rects
        const int m = res->S(16);
        const int cw = res->S(kClientWidthLogical);
        res->headerHeight = res->S(58);
        res->card1Rect = RECT{ m, res->S(72), cw - m, res->S(144) };
        res->card2Rect = RECT{ m, res->S(156), cw - m, res->S(328) };
        res->card2DividerY = res->S(242);
        res->card3Rect = RECT{ m, res->S(340), cw - m, res->S(444) };
        res->card3DividerY = res->S(392);
        res->footerTop = res->S(454);

        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(res));

        const int innerLeft = m + res->S(16);
        const int btnWidth = res->S(98);
        const int btnHeight = res->S(30);
        const int btnX = cw - m - res->S(16) - btnWidth;
        const int editHeight = res->S(29);
        const int editWidth = btnX - innerLeft - res->S(10);

        // --- Card 1: 角色昵称 ---
        AddLabel(hwnd, 0, L"游戏昵称", innerLeft, res->S(82), res->S(120), res->S(20),
            res->sectionFont);
        AddEdit(hwnd, kNickNameId, innerLeft, res->S(105), editWidth, editHeight,
            res->normalFont, L"输入新昵称，按 Enter 直接应用", kApplyNickNameId);
        AddActionButton(hwnd, kApplyNickNameId, L"应用昵称", btnX, res->S(104),
            btnWidth, btnHeight, res->buttonFont);

        // --- Card 2: 道具与赛车管理 ---
        AddLabel(hwnd, 0, L"其它道具 ID", innerLeft, res->S(167), res->S(140), res->S(20),
            res->sectionFont);
        AddLabel(hwnd, kOtherCountId, L"", btnX - res->S(40), res->S(168),
            btnWidth + res->S(40), res->S(18), res->hintFont, SS_RIGHT);
        AddEdit(hwnd, kOtherItemId, innerLeft, res->S(190), editWidth, editHeight,
            res->normalFont, L"十进制或 0x 十六进制 ID，按 Enter 添加", kAddOtherItemId);
        AddActionButton(hwnd, kAddOtherItemId, L"添加道具", btnX, res->S(189),
            btnWidth, btnHeight, res->buttonFont);
        AddLabel(hwnd, kOtherItemHintId, L"提示：不要在此添加赛车道具，以免宝石失效",
            innerLeft, res->S(222), editWidth + btnWidth, res->S(17), res->hintFont);

        AddLabel(hwnd, 0, L"赛车道具 ID", innerLeft, res->S(251), res->S(140), res->S(20),
            res->sectionFont);
        AddLabel(hwnd, kCarCountId, L"", btnX - res->S(40), res->S(252),
            btnWidth + res->S(40), res->S(18), res->hintFont, SS_RIGHT);
        AddEdit(hwnd, kCarItemId, innerLeft, res->S(274), editWidth, editHeight,
            res->normalFont, L"输入赛车道具 ID，按 Enter 添加", kAddCarItemId);
        AddActionButton(hwnd, kAddCarItemId, L"添加赛车", btnX, res->S(273),
            btnWidth, btnHeight, res->buttonFont);
        AddLabel(hwnd, kCarItemHintId, L"提示：不要添加非赛车道具，以免出现异常",
            innerLeft, res->S(306), editWidth + btnWidth, res->S(17), res->hintFont);

        // --- Card 3: 功能开关 (Modern Toggle Switches) ---
        const int toggleW = res->S(46);
        const int toggleH = res->S(24);
        const int toggleX = cw - m - res->S(16) - toggleW;
        const int toggleLabelW = toggleX - innerLeft - res->S(12);

        AddLabel(hwnd, 0, L"227 性能开关", innerLeft, res->S(349), toggleLabelW, res->S(20),
            res->sectionFont);
        AddLabel(hwnd, kSpeed227HintId, L"当无内置性能时统一使用模板（包含自己的赛车）",
            innerLeft, res->S(370), toggleLabelW, res->S(18), res->hintFont);
        AddToggleSwitch(hwnd, kSpeed227Id, toggleX, res->S(355), toggleW, toggleH);

        AddLabel(hwnd, 0, L"宝石开关", innerLeft, res->S(400), toggleLabelW, res->S(20),
            res->sectionFont);
        AddLabel(hwnd, kGemSwitchHintId, L"新添加的赛车切换频道即可自动添加宝石",
            innerLeft, res->S(421), toggleLabelW, res->S(18), res->hintFont);
        AddToggleSwitch(hwnd, kGemSwitchId, toggleX, res->S(406), toggleW, toggleH);

        // Load initial NickName & item counts
        std::string nickName;
        {
            std::lock_guard<std::mutex> lock(PacketData::profileDataMutex);
            extern std::string NickName;
            nickName = NickName;
        }
        SetWindowTextW(GetDlgItem(hwnd, kNickNameId), Utf8ToWide(nickName).c_str());
        UpdateItemCountBadges(hwnd);

        res->homeKeyDown = (GetAsyncKeyState(VK_HOME) & 0x8000) != 0;
        SetTimer(hwnd, kHomeKeyTimerId, 50, nullptr);
        return 0;
    }
    case WM_TIMER:
        if (wParam == kHomeKeyTimerId) {
            auto* res = reinterpret_cast<UiResources*>(
                GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            if (res == nullptr) return 0;

            const bool homeKeyDown = (GetAsyncKeyState(VK_HOME) & 0x8000) != 0;
            if (homeKeyDown && !res->homeKeyDown) {
                ToggleWindowVisibility(hwnd);
            }
            res->homeKeyDown = homeKeyDown;
            return 0;
        }
        break;
    // 保留该消息入口供窗口自动化测试使用；实际 Home 检测不再依赖
    // RegisterHotKey，因此窗口隐藏后仍可触发。
    case WM_HOTKEY:
        if (wParam == kToggleWindowHotkeyId) {
            ToggleWindowVisibility(hwnd);
            return 0;
        }
        break;
    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED) {
            auto* res = reinterpret_cast<UiResources*>(
                GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            const int id = LOWORD(wParam);
            if (id == kApplyNickNameId) {
                const std::string nickName = WideToUtf8(
                    GetControlText(hwnd, kNickNameId));
                const bool persisted = RuntimeSettings::SetNickName(nickName);
                SetStatus(hwnd,
                    persisted ? L"昵称已应用并保存到配置" : L"昵称已应用，但配置文件写入失败",
                    persisted ? StatusTone::Success : StatusTone::Warning);
            }
            else if (id == kAddOtherItemId) {
                uint32_t itemId = 0;
                if (!ParseItemId(hwnd, kOtherItemId, itemId)) {
                    SetStatus(hwnd, L"其它道具 ID 无效，请输入正整数或 0x 十六进制数字",
                        StatusTone::Error);
                } else {
                    ShowAddResult(hwnd,
                        RuntimeSettings::AddOtherItem(itemId), itemId,
                        L"其它道具");
                    SetWindowTextW(GetDlgItem(hwnd, kOtherItemId), L"");
                }
            }
            else if (id == kAddCarItemId) {
                uint32_t itemId = 0;
                if (!ParseItemId(hwnd, kCarItemId, itemId)) {
                    SetStatus(hwnd, L"赛车道具 ID 无效，请输入正整数或 0x 十六进制数字",
                        StatusTone::Error);
                } else {
                    ShowAddResult(hwnd,
                        RuntimeSettings::AddCarItem(itemId), itemId,
                        L"赛车道具");
                    SetWindowTextW(GetDlgItem(hwnd, kCarItemId), L"");
                }
            }
            else if (id == kSpeed227Id && res != nullptr) {
                res->speed227Checked = !res->speed227Checked;
                const bool persisted = RuntimeSettings::SetSpeed227(res->speed227Checked);
                InvalidateRect(GetDlgItem(hwnd, kSpeed227Id), nullptr, FALSE);
                SetStatus(hwnd,
                    res->speed227Checked
                        ? (persisted ? L"227 性能开关已开启" : L"227 性能开关已开启（保存失败）")
                        : (persisted ? L"227 性能开关已关闭" : L"227 性能开关已关闭（保存失败）"),
                    persisted ? (res->speed227Checked ? StatusTone::Success : StatusTone::Info)
                              : StatusTone::Warning);
            }
            else if (id == kGemSwitchId && res != nullptr) {
                res->gemSwitchChecked = !res->gemSwitchChecked;
                const bool persisted = RuntimeSettings::SetGemSwitch(res->gemSwitchChecked);
                InvalidateRect(GetDlgItem(hwnd, kGemSwitchId), nullptr, FALSE);
                SetStatus(hwnd,
                    res->gemSwitchChecked
                        ? (persisted ? L"宝石开关已开启" : L"宝石开关已开启（保存失败）")
                        : (persisted ? L"宝石开关已关闭" : L"宝石开关已关闭（保存失败）"),
                    persisted ? (res->gemSwitchChecked ? StatusTone::Success : StatusTone::Info)
                              : StatusTone::Warning);
            }
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        const auto* res = reinterpret_cast<UiResources*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(hwnd, &paint);
        RECT client{};
        GetClientRect(hwnd, &client);

        const int w = client.right - client.left;
        const int h = client.bottom - client.top;
        HDC memDc = CreateCompatibleDC(dc);
        HBITMAP memBmp = (memDc && w > 0 && h > 0)
            ? CreateCompatibleBitmap(dc, w, h) : nullptr;
        if (memDc && memBmp) {
            HGDIOBJ oldBmp = SelectObject(memDc, memBmp);
            DrawWindowContent(memDc, client, res);
            BitBlt(dc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
            SelectObject(memDc, oldBmp);
            DeleteObject(memBmp);
            DeleteDC(memDc);
        } else {
            if (memDc) DeleteDC(memDc);
            DrawWindowContent(dc, client, res);
        }

        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_DRAWITEM:
    {
        const auto* draw = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (draw != nullptr && draw->CtlType == ODT_BUTTON) {
            const auto* res = reinterpret_cast<UiResources*>(
                GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            if (draw->CtlID == kApplyNickNameId ||
                draw->CtlID == kAddOtherItemId ||
                draw->CtlID == kAddCarItemId) {
                DrawActionButton(*draw, res);
                return TRUE;
            }
            if (draw->CtlID == kSpeed227Id || draw->CtlID == kGemSwitchId) {
                DrawToggleSwitch(*draw, res);
                return TRUE;
            }
        }
        break;
    }
    case WM_CTLCOLORSTATIC:
    {
        HDC dc = reinterpret_cast<HDC>(wParam);
        const HWND control = reinterpret_cast<HWND>(lParam);
        const int id = GetDlgCtrlID(control);
        const bool isHint = id == kOtherItemHintId || id == kCarItemHintId ||
            id == kSpeed227HintId || id == kGemSwitchHintId;
        const bool isCountBadge = id == kOtherCountId || id == kCarCountId;

        if (isCountBadge) {
            SetTextColor(dc, kBadgeText);
        } else {
            SetTextColor(dc, isHint ? kTextSecondary : kTextPrimary);
        }
        SetBkMode(dc, TRANSPARENT);

        const auto* res = reinterpret_cast<UiResources*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        return reinterpret_cast<LRESULT>(res != nullptr ?
            res->cardBrush : GetSysColorBrush(COLOR_WINDOW));
    }
    case WM_CTLCOLORBTN:
    {
        const auto* res = reinterpret_cast<UiResources*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetBkMode(dc, TRANSPARENT);
        return reinterpret_cast<LRESULT>(res != nullptr ?
            res->cardBrush : GetSysColorBrush(COLOR_WINDOW));
    }
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    case kShutdownWindowMessage:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
    {
        KillTimer(hwnd, kHomeKeyTimerId);
        auto* res = reinterpret_cast<UiResources*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (res != nullptr) {
            if (res->headerTitleFont) DeleteObject(res->headerTitleFont);
            if (res->headerBadgeFont) DeleteObject(res->headerBadgeFont);
            if (res->sectionFont) DeleteObject(res->sectionFont);
            if (res->normalFont) DeleteObject(res->normalFont);
            if (res->hintFont) DeleteObject(res->hintFont);
            if (res->buttonFont) DeleteObject(res->buttonFont);
            if (res->windowBrush) DeleteObject(res->windowBrush);
            if (res->cardBrush) DeleteObject(res->cardBrush);
            if (res->footerBrush) DeleteObject(res->footerBrush);
            if (res->borderPen) DeleteObject(res->borderPen);
            if (res->dividerPen) DeleteObject(res->dividerPen);
            delete res;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        }
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}
