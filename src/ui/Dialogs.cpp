#include "Dialogs.h"
#include "Theme.h"

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <ctime>
#include <filesystem>
#include <memory>
#include <vector>

namespace CampusLostFound::UI {

namespace {

std::string getTodayDateString() {
    std::time_t now = std::time(nullptr);
    std::tm tmLocal{};
#ifdef _WIN32
    localtime_s(&tmLocal, &now);
#else
    tmLocal = *std::localtime(&now);
#endif
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d",
                  tmLocal.tm_year + 1900, tmLocal.tm_mon + 1, tmLocal.tm_mday);
    return std::string(buf);
}

std::wstring getControlText(HWND hwnd) {
    const int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return L"";
    std::wstring buf(static_cast<std::size_t>(len) + 1, L'\0');
    GetWindowTextW(hwnd, &buf[0], len + 1);
    buf.resize(static_cast<std::size_t>(len));
    return buf;
}

HFONT createUiFont(int ptSize, UINT dpi, bool bold = false) {
    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(ptSize, static_cast<int>(dpi), 72);
    lf.lfWeight = bold ? FW_SEMIBOLD : FW_NORMAL;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcscpy_s(lf.lfFaceName, L"Segoe UI");
    return CreateFontIndirectW(&lf);
}

void centerWindowToParent(HWND hwnd, HWND parent) {
    RECT rcWin{}, rcParent{};
    GetWindowRect(hwnd, &rcWin);
    if (parent && IsWindow(parent)) {
        GetWindowRect(parent, &rcParent);
    } else {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcParent, 0);
    }
    const int w = rcWin.right - rcWin.left;
    const int h = rcWin.bottom - rcWin.top;
    const int x = rcParent.left + ((rcParent.right - rcParent.left) - w) / 2;
    const int y = rcParent.top + ((rcParent.bottom - rcParent.top) - h) / 2;
    SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

int runModalLoop(HWND dlg, HWND parent) {
    if (parent && IsWindow(parent)) {
        EnableWindow(parent, FALSE);
    }
    ShowWindow(dlg, SW_SHOW);
    UpdateWindow(dlg);

    MSG msg{};
    while (IsWindow(dlg) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            DestroyWindow(dlg);
            break;
        }
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (parent && IsWindow(parent)) {
        EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
    }
    return 0;
}

// ============================================================================
// 1. Report Form Dialog (Add / Edit)
// ============================================================================
struct ReportFormState {
    LostFoundSystem* sys = nullptr;
    bool isEdit = false;
    Report existing;
    ReportType defaultType = ReportType::Lost;
    int* outReportId = nullptr;
    bool accepted = false;
    std::wstring errorText;

    UINT dpi = 96;
    HFONT fontNormal = nullptr;
    HFONT fontBold = nullptr;
    HFONT fontTitle = nullptr;
    HBRUSH bgBrush = nullptr;

    HWND cbType = nullptr;
    HWND edName = nullptr;
    HWND cbCategory = nullptr;
    HWND edColour = nullptr;
    HWND edLocation = nullptr;
    HWND edDate = nullptr;
    HWND edKeywords = nullptr;
    HWND cbStatus = nullptr;
    HWND btnPhotoUpload = nullptr;
    HWND btnPhotoClear = nullptr;
    HWND lblPhotoInfo = nullptr;
    HWND lblError = nullptr;
    HWND btnSave = nullptr;
    HWND btnCancel = nullptr;

    std::string selectedPhotoSource;
    std::unique_ptr<Gdiplus::Image> previewImage;
};

constexpr int IDC_RF_SAVE = 1001;
constexpr int IDC_RF_CANCEL = 1002;
constexpr int IDC_RF_PHOTO_UPLOAD = 1003;
constexpr int IDC_RF_PHOTO_CLEAR = 1004;

void refreshReportFormPreview(ReportFormState* st, HWND hwnd) {
    if (!st) return;
    st->previewImage.reset();
    if (!st->selectedPhotoSource.empty()) {
        const std::string resolved = st->sys->resolvePhotoPath(st->selectedPhotoSource);
        const std::wstring wPath = toWide(resolved);
        auto img = std::make_unique<Gdiplus::Image>(wPath.c_str());
        if (img->GetLastStatus() == Gdiplus::Ok) {
            st->previewImage = std::move(img);
        }
        const std::filesystem::path p = std::filesystem::u8path(st->selectedPhotoSource);
        SetWindowTextW(st->lblPhotoInfo, toWide(p.filename().u8string()).c_str());
        EnableWindow(st->btnPhotoClear, TRUE);
    } else {
        SetWindowTextW(st->lblPhotoInfo, L"No photo attached (PNG, JPG, BMP, GIF)");
        EnableWindow(st->btnPhotoClear, FALSE);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

LRESULT CALLBACK ReportFormProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<ReportFormState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st = reinterpret_cast<ReportFormState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));

            st->dpi = getWindowDpi(hwnd);
            if (st->dpi == 0) st->dpi = 96;
            st->fontNormal = createUiFont(10, st->dpi, false);
            st->fontBold = createUiFont(10, st->dpi, true);
            st->fontTitle = createUiFont(13, st->dpi, true);
            st->bgBrush = CreateSolidBrush(RGB(255, 255, 255));

            auto S = [st](int px) { return scalePx(px, st->dpi); };

            const int pad = S(24);
            const int cw = S(472);
            const int halfW = (cw - S(12)) / 2;
            int y = S(68);

            auto makeLabel = [&](const wchar_t* text, int x, int ly, int w) {
                HWND h = CreateWindowW(L"STATIC", text, WS_CHILD | WS_VISIBLE,
                                       x, ly, w, S(18), hwnd, nullptr, nullptr, nullptr);
                SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontBold), TRUE);
                return h;
            };

            // Row 1: Type & Status
            makeLabel(L"Report Type *", pad, y, halfW);
            makeLabel(L"Status", pad + halfW + S(12), y, halfW);
            y += S(20);

            st->cbType = CreateWindowW(L"COMBOBOX", L"",
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                       pad, y, halfW, S(120), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->cbType, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Lost"));
            SendMessageW(st->cbType, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Found"));
            SendMessageW(st->cbType, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            st->cbStatus = CreateWindowW(L"COMBOBOX", L"",
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                         pad + halfW + S(12), y, halfW, S(120), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->cbStatus, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Active"));
            SendMessageW(st->cbStatus, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Resolved"));
            SendMessageW(st->cbStatus, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);
            y += S(38);

            // Row 2: Item Name
            makeLabel(L"Item Name *", pad, y, cw);
            y += S(20);
            st->edName = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                         pad, y, cw, S(28), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->edName, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);
            y += S(38);

            // Row 3: Category & Colour
            makeLabel(L"Category *", pad, y, halfW);
            makeLabel(L"Colour", pad + halfW + S(12), y, halfW);
            y += S(20);

            st->cbCategory = CreateWindowW(L"COMBOBOX", L"",
                                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWN | CBS_AUTOHSCROLL,
                                           pad, y, halfW, S(180), hwnd, nullptr, nullptr, nullptr);
            const wchar_t* cats[] = {L"Electronics", L"Bottle", L"Wallet", L"ID & Cards",
                                     L"Keys", L"Stationery", L"Clothing", L"Accessories", L"Bags", L"Other"};
            for (const auto* c : cats) {
                SendMessageW(st->cbCategory, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(c));
            }
            SendMessageW(st->cbCategory, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            st->edColour = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                           pad + halfW + S(12), y, halfW, S(28), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->edColour, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);
            y += S(38);

            // Row 4: Location & Date
            makeLabel(L"Campus Location", pad, y, halfW);
            makeLabel(L"Date (YYYY-MM-DD) *", pad + halfW + S(12), y, halfW);
            y += S(20);

            st->edLocation = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                             pad, y, halfW, S(28), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->edLocation, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            st->edDate = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                         pad + halfW + S(12), y, halfW, S(28), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->edDate, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);
            y += S(38);

            // Row 5: Keywords
            makeLabel(L"Descriptive Keywords (comma or space separated)", pad, y, cw);
            y += S(20);
            st->edKeywords = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL,
                                             pad, y, cw, S(56), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->edKeywords, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);
            y += S(66);

            // Row 6: Item Photo Upload (Optional)
            makeLabel(L"Item Photo (Optional - helpful for Lost & Found verification)", pad, y, cw);
            y += S(22);

            const int previewX = pad + S(96);
            st->lblPhotoInfo = CreateWindowW(L"STATIC", L"No photo attached",
                                             WS_CHILD | WS_VISIBLE | SS_ENDELLIPSIS,
                                             previewX, y + S(4), cw - S(96), S(20),
                                             hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->lblPhotoInfo, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            st->btnPhotoUpload = CreateWindowW(L"BUTTON", L"Upload Photo...",
                                               WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                               previewX, y + S(32), S(128), S(30),
                                               hwnd, reinterpret_cast<HMENU>(IDC_RF_PHOTO_UPLOAD), nullptr, nullptr);
            SendMessageW(st->btnPhotoUpload, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            st->btnPhotoClear = CreateWindowW(L"BUTTON", L"Remove",
                                              WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                              previewX + S(136), y + S(32), S(86), S(30),
                                              hwnd, reinterpret_cast<HMENU>(IDC_RF_PHOTO_CLEAR), nullptr, nullptr);
            SendMessageW(st->btnPhotoClear, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);
            y += S(92);

            // Error label
            st->lblError = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE,
                                         pad, y, cw, S(22), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->lblError, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);
            y += S(28);

            // Buttons
            st->btnCancel = CreateWindowW(L"BUTTON", L"Cancel",
                                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                          pad + cw - S(220), y, S(100), S(34),
                                          hwnd, reinterpret_cast<HMENU>(IDC_RF_CANCEL), nullptr, nullptr);
            SendMessageW(st->btnCancel, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            st->btnSave = CreateWindowW(L"BUTTON", st->isEdit ? L"Update Report" : L"Save Report",
                                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                        pad + cw - S(112), y, S(112), S(34),
                                        hwnd, reinterpret_cast<HMENU>(IDC_RF_SAVE), nullptr, nullptr);
            SendMessageW(st->btnSave, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontBold), TRUE);

            // Populate values
            if (st->isEdit) {
                SendMessageW(st->cbType, CB_SETCURSEL,
                             st->existing.getType() == ReportType::Lost ? 0 : 1, 0);
                SendMessageW(st->cbStatus, CB_SETCURSEL,
                             st->existing.getStatus() == ReportStatus::Active ? 0 : 1, 0);
                SetWindowTextW(st->edName, toWide(st->existing.getItemName()).c_str());
                SetWindowTextW(st->cbCategory, toWide(st->existing.getCategory()).c_str());
                SetWindowTextW(st->edColour, toWide(st->existing.getColour()).c_str());
                SetWindowTextW(st->edLocation, toWide(st->existing.getLocation()).c_str());
                SetWindowTextW(st->edDate, toWide(st->existing.getDate()).c_str());
                SetWindowTextW(st->edKeywords, toWide(st->existing.getKeywords()).c_str());
                st->selectedPhotoSource = st->existing.getPhotoPath();
            } else {
                SendMessageW(st->cbType, CB_SETCURSEL,
                             st->defaultType == ReportType::Lost ? 0 : 1, 0);
                SendMessageW(st->cbStatus, CB_SETCURSEL, 0, 0);
                EnableWindow(st->cbStatus, FALSE);
                SetWindowTextW(st->edDate, toWide(getTodayDateString()).c_str());
            }

            refreshReportFormPreview(st, hwnd);
            SetFocus(st->edName);
            centerWindowToParent(hwnd, GetWindow(hwnd, GW_OWNER));
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            HWND ctrl = reinterpret_cast<HWND>(lParam);
            SetBkColor(hdc, RGB(255, 255, 255));
            if (st && ctrl == st->lblError) {
                SetTextColor(hdc, RGB(220, 38, 38));
            } else {
                SetTextColor(hdc, RGB(51, 65, 85));
            }
            return reinterpret_cast<LRESULT>(st ? st->bgBrush : GetStockObject(WHITE_BRUSH));
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            if (st) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                Gdiplus::Graphics g(hdc);
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
                g.Clear(Colors::Surface);

                auto SF = [st](float px) { return scaleF(px, st->dpi); };
                Gdiplus::SolidBrush headerBg(Colors::SurfaceAlt);
                g.FillRectangle(&headerBg, 0.0f, 0.0f, static_cast<float>(rc.right), SF(54.0f));
                Gdiplus::Pen borderPen(Colors::Border, 1.0f);
                g.DrawLine(&borderPen, 0.0f, SF(54.0f), static_cast<float>(rc.right), SF(54.0f));

                Gdiplus::Font titleF(L"Segoe UI", 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
                Gdiplus::SolidBrush tb(Colors::TextPrimary);
                std::wstring heading = st->isEdit
                    ? (L"Edit Report #" + std::to_wstring(st->existing.getId()))
                    : L"Create New Report";
                g.DrawString(heading.c_str(), -1, &titleF,
                             Gdiplus::PointF(SF(24.0f), SF(15.0f)), &tb);

                // Photo thumbnail preview box (at y=408..488)
                Gdiplus::RectF photoBox(SF(24.0f), SF(408.0f), SF(80.0f), SF(80.0f));
                drawImageFit(g, st->previewImage.get(), photoBox, SF(8.0f),
                             Colors::SurfaceAlt, Colors::Border);
                if (!st->previewImage) {
                    drawIcon(g, IconKind::Image, photoBox.X + SF(26.0f), photoBox.Y + SF(26.0f),
                             SF(28.0f), Colors::TextMuted);
                }
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wParam);
            if (id == IDC_RF_PHOTO_UPLOAD && st) {
                wchar_t fileBuf[MAX_PATH] = L"";
                OPENFILENAMEW ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hwnd;
                ofn.lpstrFilter = L"Image Files (*.png;*.jpg;*.jpeg;*.bmp;*.gif)\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = fileBuf;
                ofn.nMaxFile = MAX_PATH;
                ofn.lpstrTitle = L"Select Item Photo";
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                if (GetOpenFileNameW(&ofn)) {
                    st->selectedPhotoSource = toUtf8(fileBuf);
                    SetWindowTextW(st->lblError, L"");
                    refreshReportFormPreview(st, hwnd);
                }
                return 0;
            }
            if (id == IDC_RF_PHOTO_CLEAR && st) {
                st->selectedPhotoSource.clear();
                refreshReportFormPreview(st, hwnd);
                return 0;
            }
            if (id == IDC_RF_CANCEL && st) {
                st->accepted = false;
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_RF_SAVE && st) {
                const int typeIdx = static_cast<int>(SendMessageW(st->cbType, CB_GETCURSEL, 0, 0));
                const int statusIdx = static_cast<int>(SendMessageW(st->cbStatus, CB_GETCURSEL, 0, 0));
                const ReportType rType = (typeIdx == 1) ? ReportType::Found : ReportType::Lost;
                const ReportStatus rStatus = (statusIdx == 1) ? ReportStatus::Resolved : ReportStatus::Active;

                std::string storedPhotoPath;
                std::string err;
                if (!st->selectedPhotoSource.empty()) {
                    if (!st->sys->importPhotoFile(st->selectedPhotoSource, storedPhotoPath, err)) {
                        SetWindowTextW(st->lblError, toWide(err).c_str());
                        return 0;
                    }
                }

                Report candidate(
                    st->isEdit ? st->existing.getId() : 0,
                    toUtf8(getControlText(st->edName)),
                    toUtf8(getControlText(st->cbCategory)),
                    toUtf8(getControlText(st->edColour)),
                    toUtf8(getControlText(st->edLocation)),
                    toUtf8(getControlText(st->edDate)),
                    toUtf8(getControlText(st->edKeywords)),
                    rType,
                    rStatus,
                    storedPhotoPath);

                bool ok = false;
                if (st->isEdit) {
                    ok = st->sys->updateReport(candidate, err);
                } else {
                    ok = st->sys->addReport(candidate, err, st->outReportId);
                }

                if (!ok) {
                    SetWindowTextW(st->lblError, toWide(err).c_str());
                    return 0;
                }

                st->sys->saveData();
                st->accepted = true;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_DESTROY: {
            if (st) {
                if (st->fontNormal) DeleteObject(st->fontNormal);
                if (st->fontBold) DeleteObject(st->fontBold);
                if (st->fontTitle) DeleteObject(st->fontTitle);
                if (st->bgBrush) DeleteObject(st->bgBrush);
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ============================================================================
// 2. Report Details Dialog
// ============================================================================
struct DetailsState {
    LostFoundSystem* sys = nullptr;
    int reportId = 0;
    DetailsResult result = DetailsResult::Closed;
    std::string statusMsg;
    UINT dpi = 96;
    HFONT fontNormal = nullptr;
    HFONT fontBold = nullptr;
    std::unique_ptr<Gdiplus::Image> photoImage;
    std::string resolvedPhoto;
    HWND btnOpenPhoto = nullptr;
};

constexpr int IDC_DT_EDIT = 2001;
constexpr int IDC_DT_DELETE = 2002;
constexpr int IDC_DT_MATCH = 2003;
constexpr int IDC_DT_CLAIM = 2004;
constexpr int IDC_DT_RESOLVE = 2005;
constexpr int IDC_DT_CLOSE = 2006;
constexpr int IDC_DT_OPEN_PHOTO = 2007;

void reloadDetailsPhoto(DetailsState* st) {
    if (!st) return;
    st->photoImage.reset();
    st->resolvedPhoto.clear();
    const Report* r = st->sys->searchById(st->reportId);
    if (r && !r->getPhotoPath().empty()) {
        st->resolvedPhoto = st->sys->resolvePhotoPath(r->getPhotoPath());
        auto img = std::make_unique<Gdiplus::Image>(toWide(st->resolvedPhoto).c_str());
        if (img->GetLastStatus() == Gdiplus::Ok) {
            st->photoImage = std::move(img);
        }
    }
    if (st->btnOpenPhoto) {
        EnableWindow(st->btnOpenPhoto, st->photoImage != nullptr ? TRUE : FALSE);
    }
}

LRESULT CALLBACK DetailsProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<DetailsState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st = reinterpret_cast<DetailsState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            st->dpi = getWindowDpi(hwnd);
            if (st->dpi == 0) st->dpi = 96;
            st->fontNormal = createUiFont(9, st->dpi, false);
            st->fontBold = createUiFont(9, st->dpi, true);

            const Report* r = st->sys->searchById(st->reportId);
            auto S = [st](int px) { return scalePx(px, st->dpi); };

            int bx = S(24);
            const int by = S(380);
            auto addBtn = [&](const wchar_t* text, int id, int w, bool def = false) {
                HWND b = CreateWindowW(L"BUTTON", text,
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                           (def ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON),
                                       bx, by, S(w), S(32), hwnd,
                                       reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                       nullptr, nullptr);
                SendMessageW(b, WM_SETFONT,
                             reinterpret_cast<WPARAM>(def ? st->fontBold : st->fontNormal), TRUE);
                bx += S(w + 8);
                return b;
            };

            if (r != nullptr) {
                addBtn(L"Edit", IDC_DT_EDIT, 68);
                addBtn(L"Delete", IDC_DT_DELETE, 72);
                if (r->getType() == ReportType::Lost) {
                    addBtn(L"Find Matches", IDC_DT_MATCH, 108, true);
                } else if (r->getStatus() == ReportStatus::Active) {
                    addBtn(L"Submit Claim", IDC_DT_CLAIM, 108, true);
                }
                if (r->getStatus() == ReportStatus::Active) {
                    addBtn(L"Mark Resolved", IDC_DT_RESOLVE, 110);
                }
            }

            st->btnOpenPhoto = CreateWindowW(L"BUTTON", L"Open Full Image",
                                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                             S(520), S(316), S(204), S(30), hwnd,
                                             reinterpret_cast<HMENU>(IDC_DT_OPEN_PHOTO), nullptr, nullptr);
            SendMessageW(st->btnOpenPhoto, WM_SETFONT,
                         reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            CreateWindowW(L"BUTTON", L"Close", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                          S(644), by, S(80), S(32), hwnd,
                          reinterpret_cast<HMENU>(IDC_DT_CLOSE), nullptr, nullptr);
            SendMessageW(GetDlgItem(hwnd, IDC_DT_CLOSE), WM_SETFONT,
                         reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            reloadDetailsPhoto(st);
            centerWindowToParent(hwnd, GetWindow(hwnd, GW_OWNER));
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            if (st) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                Gdiplus::Graphics g(hdc);
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
                g.Clear(Colors::Surface);

                auto SF = [st](float px) { return scaleF(px, st->dpi); };
                const Report* r = st->sys->searchById(st->reportId);

                Gdiplus::SolidBrush topBg(Colors::SurfaceAlt);
                g.FillRectangle(&topBg, 0.0f, 0.0f, static_cast<float>(rc.right), SF(64.0f));
                Gdiplus::Pen borderPen(Colors::Border, 1.0f);
                g.DrawLine(&borderPen, 0.0f, SF(64.0f), static_cast<float>(rc.right), SF(64.0f));

                Gdiplus::Font titleF(L"Segoe UI", 13.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
                Gdiplus::Font subF(L"Segoe UI", 9.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
                Gdiplus::Font lblF(L"Segoe UI", 9.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
                Gdiplus::Font valF(L"Segoe UI", 10.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
                Gdiplus::Font pillF(L"Segoe UI", 8.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);

                Gdiplus::SolidBrush textP(Colors::TextPrimary);
                Gdiplus::SolidBrush textS(Colors::TextSecondary);
                Gdiplus::SolidBrush textM(Colors::TextMuted);

                if (r == nullptr) {
                    g.DrawString(L"Report not found.", -1, &titleF,
                                 Gdiplus::PointF(SF(24.0f), SF(20.0f)), &textP);
                } else {
                    g.DrawString(toWide(r->getItemName()).c_str(), -1, &titleF,
                                 Gdiplus::PointF(SF(24.0f), SF(14.0f)), &textP);
                    std::wstring idSub = L"Report #" + std::to_wstring(r->getId()) +
                                         L"  |  " + toWide(r->getCategory());
                    g.DrawString(idSub.c_str(), -1, &subF,
                                 Gdiplus::PointF(SF(24.0f), SF(38.0f)), &textS);

                    const bool isLost = (r->getType() == ReportType::Lost);
                    drawPill(g, Gdiplus::RectF(SF(564.0f), SF(20.0f), SF(68.0f), SF(24.0f)),
                             isLost ? L"Lost" : L"Found", pillF,
                             isLost ? Colors::LostBg : Colors::FoundBg,
                             isLost ? Colors::LostText : Colors::FoundText,
                             isLost ? Colors::LostBorder : Colors::FoundBorder);

                    const bool isActive = (r->getStatus() == ReportStatus::Active);
                    drawPill(g, Gdiplus::RectF(SF(640.0f), SF(20.0f), SF(84.0f), SF(24.0f)),
                             isActive ? L"Active" : L"Resolved", pillF,
                             isActive ? Colors::ActiveBg : Colors::ResolvedBg,
                             isActive ? Colors::ActiveText : Colors::ResolvedText,
                             isActive ? Colors::ActiveBorder : Colors::ResolvedBorder);

                    struct Row { const wchar_t* label; std::wstring val; };
                    const Row rows[] = {
                        {L"Category", toWide(r->getCategory())},
                        {L"Colour", toWide(r->getColour().empty() ? "-" : r->getColour())},
                        {L"Location", toWide(r->getLocation().empty() ? "-" : r->getLocation())},
                        {L"Date Reported", toWide(r->getDate())},
                        {L"Keywords / Notes", toWide(r->getKeywords().empty() ? "None provided" : r->getKeywords())}
                    };

                    const float leftColW = SF(476.0f);
                    float y = SF(84.0f);
                    for (int i = 0; i < 5; ++i) {
                        Gdiplus::RectF rowCard(SF(24.0f), y, leftColW,
                                               i == 4 ? SF(84.0f) : SF(42.0f));
                        fillRoundRect(g, rowCard, SF(8.0f), Colors::SurfaceAlt);
                        strokeRoundRect(g, rowCard, SF(8.0f), Colors::Border, 1.0f);

                        g.DrawString(rows[i].label, -1, &lblF,
                                     Gdiplus::PointF(rowCard.X + SF(14.0f), rowCard.Y + SF(12.0f)),
                                     &textS);

                        Gdiplus::RectF valRect(rowCard.X + SF(142.0f), rowCard.Y + SF(10.0f),
                                               rowCard.Width - SF(154.0f), rowCard.Height - SF(16.0f));
                        g.DrawString(rows[i].val.c_str(), -1, &valF, valRect, nullptr, &textP);
                        y += rowCard.Height + SF(8.0f);
                    }

                    // Right-hand Photo Card
                    g.DrawString(L"ITEM PHOTO", -1, &lblF,
                                 Gdiplus::PointF(SF(520.0f), SF(84.0f)), &textS);
                    Gdiplus::RectF photoFrame(SF(520.0f), SF(106.0f), SF(204.0f), SF(200.0f));
                    drawImageFit(g, st->photoImage.get(), photoFrame, SF(10.0f),
                                 Colors::SurfaceAlt, Colors::Border);
                    if (!st->photoImage) {
                        drawIcon(g, IconKind::Image, photoFrame.X + SF(84.0f), photoFrame.Y + SF(68.0f),
                                 SF(36.0f), Colors::TextMuted);
                        Gdiplus::StringFormat sf;
                        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
                        g.DrawString(L"No photo uploaded", -1, &subF,
                                     Gdiplus::RectF(photoFrame.X, photoFrame.Y + SF(116.0f),
                                                    photoFrame.Width, SF(24.0f)),
                                     &sf, &textM);
                    }
                }
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_COMMAND: {
            if (!st) break;
            const int id = LOWORD(wParam);
            if (id == IDC_DT_CLOSE) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_DT_OPEN_PHOTO) {
                if (!st->resolvedPhoto.empty()) {
                    ShellExecuteW(hwnd, L"open", toWide(st->resolvedPhoto).c_str(),
                                  nullptr, nullptr, SW_SHOWNORMAL);
                }
                return 0;
            }
            if (id == IDC_DT_EDIT) {
                const Report* r = st->sys->searchById(st->reportId);
                if (r && ShowReportFormDialog(hwnd, *st->sys, true, r, r->getType())) {
                    st->result = DetailsResult::Modified;
                    st->statusMsg = "Updated report #" + std::to_string(st->reportId);
                    reloadDetailsPhoto(st);
                    InvalidateRect(hwnd, nullptr, TRUE);
                }
                return 0;
            }
            if (id == IDC_DT_DELETE) {
                const int ans = MessageBoxW(
                    hwnd,
                    (L"Delete Report #" + std::to_wstring(st->reportId) + L"?\nYou can still undo this action from the top toolbar.").c_str(),
                    L"Confirm Delete", MB_YESNO | MB_ICONWARNING);
                if (ans == IDYES) {
                    std::string err;
                    if (st->sys->deleteReport(st->reportId, err)) {
                        st->sys->saveData();
                        st->result = DetailsResult::Deleted;
                        st->statusMsg = "Deleted report #" + std::to_string(st->reportId);
                        DestroyWindow(hwnd);
                    } else {
                        MessageBoxW(hwnd, toWide(err).c_str(), L"Error", MB_OK | MB_ICONERROR);
                    }
                }
                return 0;
            }
            if (id == IDC_DT_MATCH) {
                st->result = DetailsResult::FindMatchesForReport;
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_DT_CLAIM) {
                st->result = DetailsResult::SubmitClaimForReport;
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_DT_RESOLVE) {
                std::string err;
                if (st->sys->markReportResolved(st->reportId, err)) {
                    st->sys->saveData();
                    st->result = DetailsResult::Modified;
                    st->statusMsg = "Report #" + std::to_string(st->reportId) + " marked Resolved";
                    DestroyWindow(hwnd);
                } else {
                    MessageBoxW(hwnd, toWide(err).c_str(), L"Error", MB_OK | MB_ICONERROR);
                }
                return 0;
            }
            break;
        }
        case WM_DESTROY: {
            if (st) {
                if (st->fontNormal) DeleteObject(st->fontNormal);
                if (st->fontBold) DeleteObject(st->fontBold);
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ============================================================================
// 3. Submit Claim Dialog
// ============================================================================
struct ClaimFormState {
    LostFoundSystem* sys = nullptr;
    int preselectedReportId = 0;
    std::vector<int> candidateIds;
    bool accepted = false;
    std::string statusMsg;

    UINT dpi = 96;
    HFONT fontNormal = nullptr;
    HFONT fontBold = nullptr;
    HBRUSH bgBrush = nullptr;

    HWND cbReport = nullptr;
    HWND edClaimant = nullptr;
    HWND edDetails = nullptr;
    HWND lblError = nullptr;
};

constexpr int IDC_CF_SUBMIT = 3001;
constexpr int IDC_CF_CANCEL = 3002;

LRESULT CALLBACK ClaimFormProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<ClaimFormState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st = reinterpret_cast<ClaimFormState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            st->dpi = getWindowDpi(hwnd);
            if (st->dpi == 0) st->dpi = 96;
            st->fontNormal = createUiFont(10, st->dpi, false);
            st->fontBold = createUiFont(10, st->dpi, true);
            st->bgBrush = CreateSolidBrush(RGB(255, 255, 255));

            auto S = [st](int px) { return scalePx(px, st->dpi); };
            const int pad = S(24);
            const int cw = S(432);
            int y = S(70);

            auto makeLabel = [&](const wchar_t* text, int ly) {
                HWND h = CreateWindowW(L"STATIC", text, WS_CHILD | WS_VISIBLE,
                                       pad, ly, cw, S(18), hwnd, nullptr, nullptr, nullptr);
                SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontBold), TRUE);
            };

            makeLabel(L"Active Report to Claim *", y);
            y += S(22);
            st->cbReport = CreateWindowW(L"COMBOBOX", L"",
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                                         pad, y, cw, S(200), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->cbReport, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            const std::vector<Report> activeReports = st->sys->searchReports("", -1, 0);
            int selIdx = 0;
            for (const auto& r : activeReports) {
                if (r.getType() == ReportType::Found || r.getId() == st->preselectedReportId) {
                    const int idx = static_cast<int>(st->candidateIds.size());
                    st->candidateIds.push_back(r.getId());
                    std::wstring entry = L"#" + std::to_wstring(r.getId()) + L" - " +
                                         toWide(r.getItemName()) + L" (" +
                                         toWide(r.getTypeString()) + L", " +
                                         toWide(r.getLocation()) + L")";
                    SendMessageW(st->cbReport, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(entry.c_str()));
                    if (r.getId() == st->preselectedReportId) {
                        selIdx = idx;
                    }
                }
            }
            if (!st->candidateIds.empty()) {
                SendMessageW(st->cbReport, CB_SETCURSEL, selIdx, 0);
            }
            y += S(40);

            makeLabel(L"Claimant Full Name *", y);
            y += S(22);
            st->edClaimant = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                             pad, y, cw, S(28), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->edClaimant, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);
            y += S(40);

            makeLabel(L"Ownership Proof / Claim Details *", y);
            y += S(22);
            st->edDetails = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL,
                                            pad, y, cw, S(82), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->edDetails, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);
            y += S(92);

            st->lblError = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE,
                                         pad, y, cw, S(22), hwnd, nullptr, nullptr, nullptr);
            SendMessageW(st->lblError, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);
            y += S(28);

            HWND btnCancel = CreateWindowW(L"BUTTON", L"Cancel",
                                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                           pad + cw - S(228), y, S(100), S(34),
                                           hwnd, reinterpret_cast<HMENU>(IDC_CF_CANCEL), nullptr, nullptr);
            SendMessageW(btnCancel, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            HWND btnSub = CreateWindowW(L"BUTTON", L"Submit Claim",
                                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                        pad + cw - S(120), y, S(120), S(34),
                                        hwnd, reinterpret_cast<HMENU>(IDC_CF_SUBMIT), nullptr, nullptr);
            SendMessageW(btnSub, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontBold), TRUE);

            SetFocus(st->edClaimant);
            centerWindowToParent(hwnd, GetWindow(hwnd, GW_OWNER));
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            HWND ctrl = reinterpret_cast<HWND>(lParam);
            SetBkColor(hdc, RGB(255, 255, 255));
            if (st && ctrl == st->lblError) {
                SetTextColor(hdc, RGB(220, 38, 38));
            } else {
                SetTextColor(hdc, RGB(51, 65, 85));
            }
            return reinterpret_cast<LRESULT>(st ? st->bgBrush : GetStockObject(WHITE_BRUSH));
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            if (st) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                Gdiplus::Graphics g(hdc);
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
                g.Clear(Colors::Surface);

                auto SF = [st](float px) { return scaleF(px, st->dpi); };
                Gdiplus::SolidBrush topBg(Colors::SurfaceAlt);
                g.FillRectangle(&topBg, 0.0f, 0.0f, static_cast<float>(rc.right), SF(54.0f));
                Gdiplus::Pen borderPen(Colors::Border, 1.0f);
                g.DrawLine(&borderPen, 0.0f, SF(54.0f), static_cast<float>(rc.right), SF(54.0f));

                Gdiplus::Font titleF(L"Segoe UI", 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
                Gdiplus::SolidBrush tb(Colors::TextPrimary);
                g.DrawString(L"Submit Claim Request (FIFO Queue)", -1, &titleF,
                             Gdiplus::PointF(SF(24.0f), SF(15.0f)), &tb);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_COMMAND: {
            if (!st) break;
            const int id = LOWORD(wParam);
            if (id == IDC_CF_CANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_CF_SUBMIT) {
                if (st->candidateIds.empty()) {
                    SetWindowTextW(st->lblError, L"No active Found reports are available to claim.");
                    return 0;
                }
                const int sel = static_cast<int>(SendMessageW(st->cbReport, CB_GETCURSEL, 0, 0));
                if (sel < 0 || sel >= static_cast<int>(st->candidateIds.size())) {
                    SetWindowTextW(st->lblError, L"Please select a report.");
                    return 0;
                }
                const int reportId = st->candidateIds[static_cast<std::size_t>(sel)];
                std::string err;
                if (!st->sys->submitClaim(reportId,
                                          toUtf8(getControlText(st->edClaimant)),
                                          toUtf8(getControlText(st->edDetails)),
                                          err)) {
                    SetWindowTextW(st->lblError, toWide(err).c_str());
                    return 0;
                }
                st->accepted = true;
                st->statusMsg = "Claim queued (FIFO) for Report #" + std::to_string(reportId);
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_DESTROY: {
            if (st) {
                if (st->fontNormal) DeleteObject(st->fontNormal);
                if (st->fontBold) DeleteObject(st->fontBold);
                if (st->bgBrush) DeleteObject(st->bgBrush);
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ============================================================================
// 4. Operator Claim Review Dialog (FIFO Next)
// ============================================================================
struct ClaimReviewState {
    LostFoundSystem* sys = nullptr;
    ClaimRequest claim;
    bool handled = false;
    std::string statusMsg;
    UINT dpi = 96;
    HFONT fontNormal = nullptr;
    HFONT fontBold = nullptr;
};

constexpr int IDC_CR_APPROVE = 4001;
constexpr int IDC_CR_REJECT = 4002;
constexpr int IDC_CR_CANCEL = 4003;

LRESULT CALLBACK ClaimReviewProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<ClaimReviewState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st = reinterpret_cast<ClaimReviewState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            st->dpi = getWindowDpi(hwnd);
            if (st->dpi == 0) st->dpi = 96;
            st->fontNormal = createUiFont(9, st->dpi, false);
            st->fontBold = createUiFont(9, st->dpi, true);

            auto S = [st](int px) { return scalePx(px, st->dpi); };
            const int by = S(320);

            HWND bApprove = CreateWindowW(L"BUTTON", L"Approve & Mark Resolved",
                                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                          S(24), by, S(178), S(34), hwnd,
                                          reinterpret_cast<HMENU>(IDC_CR_APPROVE), nullptr, nullptr);
            SendMessageW(bApprove, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontBold), TRUE);

            HWND bReject = CreateWindowW(L"BUTTON", L"Reject / Dismiss",
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                         S(210), by, S(130), S(34), hwnd,
                                         reinterpret_cast<HMENU>(IDC_CR_REJECT), nullptr, nullptr);
            SendMessageW(bReject, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            HWND bCancel = CreateWindowW(L"BUTTON", L"Keep in Queue",
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                         S(392), by, S(114), S(34), hwnd,
                                         reinterpret_cast<HMENU>(IDC_CR_CANCEL), nullptr, nullptr);
            SendMessageW(bCancel, WM_SETFONT, reinterpret_cast<WPARAM>(st->fontNormal), TRUE);

            centerWindowToParent(hwnd, GetWindow(hwnd, GW_OWNER));
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            if (st) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                Gdiplus::Graphics g(hdc);
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
                g.Clear(Colors::Surface);

                auto SF = [st](float px) { return scaleF(px, st->dpi); };
                Gdiplus::SolidBrush topBg(Colors::SurfaceAlt);
                g.FillRectangle(&topBg, 0.0f, 0.0f, static_cast<float>(rc.right), SF(58.0f));
                Gdiplus::Pen borderPen(Colors::Border, 1.0f);
                g.DrawLine(&borderPen, 0.0f, SF(58.0f), static_cast<float>(rc.right), SF(58.0f));

                Gdiplus::Font titleF(L"Segoe UI", 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
                Gdiplus::Font lblF(L"Segoe UI", 9.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
                Gdiplus::Font valF(L"Segoe UI", 10.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
                Gdiplus::Font pillF(L"Segoe UI", 8.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
                Gdiplus::SolidBrush textP(Colors::TextPrimary);
                Gdiplus::SolidBrush textS(Colors::TextSecondary);

                g.DrawString(L"Operator Claim Verification", -1, &titleF,
                             Gdiplus::PointF(SF(24.0f), SF(17.0f)), &textP);
                drawPill(g, Gdiplus::RectF(SF(396.0f), SF(17.0f), SF(110.0f), SF(24.0f)),
                         L"FIFO Queue #1", pillF,
                         Colors::AmberBg, Colors::AmberText, Colors::AmberBorder);

                const Report* rep = st->sys->searchById(st->claim.reportId);
                std::wstring reportSummary = L"Report #" + std::to_wstring(st->claim.reportId);
                if (rep) {
                    reportSummary += L" - " + toWide(rep->getItemName()) +
                                     L" (" + toWide(rep->getColour()) + L", " +
                                     toWide(rep->getLocation()) + L")";
                } else {
                    reportSummary += L" (Report no longer exists)";
                }

                float y = SF(76.0f);
                auto drawBox = [&](const wchar_t* lbl, const std::wstring& val, float h) {
                    Gdiplus::RectF box(SF(24.0f), y, static_cast<float>(rc.right) - SF(48.0f), h);
                    fillRoundRect(g, box, SF(8.0f), Colors::SurfaceAlt);
                    strokeRoundRect(g, box, SF(8.0f), Colors::Border, 1.0f);
                    g.DrawString(lbl, -1, &lblF,
                                 Gdiplus::PointF(box.X + SF(12.0f), box.Y + SF(8.0f)), &textS);
                    Gdiplus::RectF vr(box.X + SF(12.0f), box.Y + SF(26.0f),
                                      box.Width - SF(24.0f), box.Height - SF(32.0f));
                    g.DrawString(val.c_str(), -1, &valF, vr, nullptr, &textP);
                    y += h + SF(10.0f);
                };

                drawBox(L"CLAIMANT", toWide(st->claim.claimantName), SF(54.0f));
                drawBox(L"TARGET REPORT", reportSummary, SF(54.0f));
                drawBox(L"OWNERSHIP PROOF / CLAIM DETAILS", toWide(st->claim.claimDetails), SF(94.0f));

                Gdiplus::Font noteF(L"Segoe UI", 8.5f, Gdiplus::FontStyleItalic, Gdiplus::UnitPoint);
                g.DrawString(L"Verify physical ownership before clicking Approve. Approving marks the report Resolved.",
                             -1, &noteF, Gdiplus::PointF(SF(24.0f), y), &textS);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_COMMAND: {
            if (!st) break;
            const int id = LOWORD(wParam);
            if (id == IDC_CR_CANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_CR_APPROVE) {
                if (st->sys->approveNextClaim(st->statusMsg)) {
                    st->sys->saveData(); 

                    st->handled = true;
                }

                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_CR_REJECT) {
                if (st->sys->rejectNextClaim(st->statusMsg)) {
                    st->handled = true;
                }
                DestroyWindow(hwnd);
                
                return 0;
            }
            break;
        }
        case WM_DESTROY: {
            if (st) {
                if (st->fontNormal) DeleteObject(st->fontNormal);
                if (st->fontBold) DeleteObject(st->fontBold);
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void ensureDialogClassesRegistered() {
    static bool registered = false;
    if (registered) return;
    registered = true;

    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);

    wc.lpfnWndProc = ReportFormProc;
    wc.lpszClassName = L"CampusFindReportFormDlg";
    RegisterClassW(&wc);

    wc.lpfnWndProc = DetailsProc;
    wc.lpszClassName = L"CampusFindDetailsDlg";
    RegisterClassW(&wc);

    wc.lpfnWndProc = ClaimFormProc;
    wc.lpszClassName = L"CampusFindClaimFormDlg";
    RegisterClassW(&wc);

    wc.lpfnWndProc = ClaimReviewProc;
    wc.lpszClassName = L"CampusFindClaimReviewDlg";
    RegisterClassW(&wc);
}

}  // namespace

bool ShowReportFormDialog(HWND parent,
                          LostFoundSystem& sys,
                          bool isEdit,
                          const Report* existing,
                          ReportType defaultType,
                          int* outReportId) {
    ensureDialogClassesRegistered();

    ReportFormState state;
    state.sys = &sys;
    state.isEdit = isEdit && (existing != nullptr);
    if (state.isEdit) {
        state.existing = *existing;
    }
    state.defaultType = defaultType;
    state.outReportId = outReportId;

    UINT dpi = parent ? getWindowDpi(parent) : getWindowDpi(nullptr);
    if (dpi == 0) dpi = 96;

    RECT wr{0, 0, scalePx(520, dpi), scalePx(582, dpi)};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&wr, style, FALSE, WS_EX_DLGMODALFRAME);

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"CampusFindReportFormDlg",
        state.isEdit ? L"Edit Report" : L"New Lost / Found Report",
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        parent, nullptr, GetModuleHandleW(nullptr), &state);

    if (!dlg) return false;
    runModalLoop(dlg, parent);
    return state.accepted;
}

DetailsResult ShowReportDetailsDialog(HWND parent,
                                      LostFoundSystem& sys,
                                      int reportId,
                                      std::string& outStatusMsg) {
    ensureDialogClassesRegistered();

    DetailsState state;
    state.sys = &sys;
    state.reportId = reportId;

    UINT dpi = parent ? getWindowDpi(parent) : getWindowDpi(nullptr);
    if (dpi == 0) dpi = 96;

    RECT wr{0, 0, scalePx(748, dpi), scalePx(432, dpi)};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&wr, style, FALSE, WS_EX_DLGMODALFRAME);

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"CampusFindDetailsDlg",
        L"Report Details",
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        parent, nullptr, GetModuleHandleW(nullptr), &state);

    if (!dlg) return DetailsResult::Closed;
    runModalLoop(dlg, parent);
    outStatusMsg = state.statusMsg;
    return state.result;
}

bool ShowClaimFormDialog(HWND parent,
                         LostFoundSystem& sys,
                         int preselectedReportId,
                         std::string& outStatusMsg) {
    ensureDialogClassesRegistered();

    ClaimFormState state;
    state.sys = &sys;
    state.preselectedReportId = preselectedReportId;

    UINT dpi = parent ? getWindowDpi(parent) : getWindowDpi(nullptr);
    if (dpi == 0) dpi = 96;

    RECT wr{0, 0, scalePx(480, dpi), scalePx(402, dpi)};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&wr, style, FALSE, WS_EX_DLGMODALFRAME);

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"CampusFindClaimFormDlg",
        L"Submit Claim Request",
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        parent, nullptr, GetModuleHandleW(nullptr), &state);

    if (!dlg) return false;
    runModalLoop(dlg, parent);
    outStatusMsg = state.statusMsg;
    return state.accepted;
}

bool ShowClaimReviewDialog(HWND parent,
                           LostFoundSystem& sys,
                           std::string& outStatusMsg) {
    ensureDialogClassesRegistered();

    ClaimRequest next;
    if (!sys.peekNextClaim(next)) {
        outStatusMsg = "No pending claim requests in the FIFO queue.";
        return false;
    }

    ClaimReviewState state;
    state.sys = &sys;
    state.claim = next;

    UINT dpi = parent ? getWindowDpi(parent) : getWindowDpi(nullptr);
    if (dpi == 0) dpi = 96;

    RECT wr{0, 0, scalePx(530, dpi), scalePx(374, dpi)};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&wr, style, FALSE, WS_EX_DLGMODALFRAME);

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"CampusFindClaimReviewDlg",
        L"Review Next Claim",
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        parent, nullptr, GetModuleHandleW(nullptr), &state);

    if (!dlg) return false;
    runModalLoop(dlg, parent);
    outStatusMsg = state.statusMsg;
    return state.handled;
}

}  // namespace CampusLostFound::UI
