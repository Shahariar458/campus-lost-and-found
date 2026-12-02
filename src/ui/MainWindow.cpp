#include "MainWindow.h"
#include "Dialogs.h"

#include <commctrl.h>
#include <algorithm>

namespace CampusLostFound::UI {

namespace {

constexpr int IDC_GLOBAL_SEARCH = 5001;

constexpr int IDC_MATCH_COMBO = 5002;
constexpr UINT_PTR TIMER_TOAST = 1;

bool pointInRect(const Gdiplus::RectF& r, float x, float y) {
    return x >= r.X && x <= (r.X + r.Width) && y >= r.Y && y <= (r.Y + r.Height);
}

std::wstring getEditString(HWND hwnd) {
    if (!hwnd) return L"";
    const int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return L"";
    std::wstring s(static_cast<std::size_t>(len) + 1, L'\0');
    GetWindowTextW(hwnd, &s[0], len + 1);
    s.resize(static_cast<std::size_t>(len));
    return s;
}

}  // namespace

MainWindow::MainWindow(LostFoundSystem& system) : sys_(system) {}

MainWindow::~MainWindow() {
    if (uiFont_) DeleteObject(uiFont_);
    if (searchBgBrush_) DeleteObject(searchBgBrush_);
}

bool MainWindow::create(HINSTANCE hInstance, int nCmdShow) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = MainWindow::WindowProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"CampusFindMainWindow";

    if (!RegisterClassExW(&wc)) {
        return false;
    }

    const int screenW = GetSystemMetrics(SM_CXSCREEN);
    const int screenH = GetSystemMetrics(SM_CYSCREEN);
    const int initW = std::min(1320, screenW - 80);
    const int initH = std::min(820, screenH - 80);
    const int x = (screenW - initW) / 2;
    const int y = (screenH - initH) / 2;

    hwnd_ = CreateWindowExW(
        0,
        L"CampusFindMainWindow",
        L"CampusFind - Campus Lost & Found Management System",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        x, y, initW, initH,
        nullptr, nullptr, hInstance, this);

    if (!hwnd_) {
        return false;
    }

    ShowWindow(hwnd_, nCmdShow);
    UpdateWindow(hwnd_);
    return true;
}

int MainWindow::runMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK MainWindow::WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        if (self) self->hwnd_ = hwnd;
    }
    if (self) {
        return self->handleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT MainWindow::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            onCreate();
            return 0;
        case WM_SIZE:
            onSize(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = Si(980);
            mmi->ptMinTrackSize.y = Si(640);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            onPaint();
            return 0;
        case WM_MOUSEMOVE:
            onMouseMove(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)));
            return 0;
        case WM_LBUTTONDOWN:
            onLButtonDown(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)));
            return 0;
        case WM_MOUSEWHEEL:
            onMouseWheel(GET_WHEEL_DELTA_WPARAM(wParam));
            return 0;
        case WM_COMMAND:
            onCommand(wParam, lParam);
            return 0;
        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkColor(hdc, RGB(248, 250, 252));
            SetTextColor(hdc, RGB(15, 23, 42));
            return reinterpret_cast<LRESULT>(searchBgBrush_);
        }
        case WM_TIMER:
            if (wParam == TIMER_TOAST) {
                KillTimer(hwnd_, TIMER_TOAST);
                toastVisible_ = false;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

void MainWindow::onCreate() {
    dpi_ = getWindowDpi(hwnd_);
    if (dpi_ == 0) dpi_ = 96;

    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(10, static_cast<int>(dpi_), 72);
    lf.lfWeight = FW_NORMAL;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcscpy_s(lf.lfFaceName, L"Segoe UI");
    uiFont_ = CreateFontIndirectW(&lf);
    searchBgBrush_ = CreateSolidBrush(RGB(248, 250, 252));

    edGlobalSearch_ = CreateWindowW(
        L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        0, 0, 200, 24,
        hwnd_, reinterpret_cast<HMENU>(IDC_GLOBAL_SEARCH), nullptr, nullptr);
    SendMessageW(edGlobalSearch_, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);
    SendMessageW(edGlobalSearch_, EM_SETCUEBANNER, TRUE,
                 reinterpret_cast<LPARAM>(L"Search ID, item, category, location..."));

    cbMatchLost_ = CreateWindowW(
        L"COMBOBOX", L"",
        WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
        0, 0, 320, 240,
        hwnd_, reinterpret_cast<HMENU>(IDC_MATCH_COMBO), nullptr, nullptr);
    SendMessageW(cbMatchLost_, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);

    layoutChildControls();
}

void MainWindow::onSize(int width, int height) {
    clientW_ = std::max(1, width);
    clientH_ = std::max(1, height);
    layoutChildControls();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::layoutChildControls() {
    const int sidebarW = Si(236);
    const int topBarH = Si(64);
    const int rightControlsW = Si(320);  // Undo + Redo + New Report
    const int searchW = std::max(Si(180), std::min(Si(320), clientW_ - sidebarW - rightControlsW - Si(220)));
    const int searchX = clientW_ - rightControlsW - searchW - Si(20);
    const int searchY = (topBarH - Si(22)) / 2 + Si(1);

    if (edGlobalSearch_) {
        MoveWindow(edGlobalSearch_, searchX + Si(30), searchY, searchW - Si(42), Si(20), TRUE);
    }

    if (cbMatchLost_) {
        if (currentPage_ == NavPage::SmartMatching) {
            const int contentX = sidebarW + Si(28);
            const int contentW = clientW_ - sidebarW - Si(56);
            const int comboW = std::max(Si(240), contentW - Si(196));
            const int comboY = topBarH + Si(160) - scrollY_;
            MoveWindow(cbMatchLost_, contentX + Si(18), comboY, comboW, Si(240), TRUE);
            ShowWindow(cbMatchLost_, (comboY >= topBarH) ? SW_SHOW : SW_HIDE);
        } else {
            ShowWindow(cbMatchLost_, SW_HIDE);
        }
    }
}

void MainWindow::refreshMatchingCombo() {
    if (!cbMatchLost_) return;
    SendMessageW(cbMatchLost_, CB_RESETCONTENT, 0, 0);
    matchComboLostIds_.clear();

    const std::vector<Report> lostReports = sys_.searchReports("", 0, -1);
    int selectIdx = 0;
    for (std::size_t i = 0; i < lostReports.size(); ++i) {
        const auto& r = lostReports[i];
        matchComboLostIds_.push_back(r.getId());
        std::wstring label = L"#" + std::to_wstring(r.getId()) + L"  " +
                             toWide(r.getItemName()) + L"  [" +
                             toWide(r.getCategory()) + L", " +
                             toWide(r.getStatusString()) + L"]";
        SendMessageW(cbMatchLost_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        if (r.getId() == selectedLostId_) {
            selectIdx = static_cast<int>(i);
        }
    }

    if (!matchComboLostIds_.empty()) {
        SendMessageW(cbMatchLost_, CB_SETCURSEL, selectIdx, 0);
        selectedLostId_ = matchComboLostIds_[static_cast<std::size_t>(selectIdx)];
    } else {
        selectedLostId_ = 0;
        currentMatches_.clear();
        hasRunMatch_ = false;
    }
}

void MainWindow::runMatchingForSelected() {
    if (selectedLostId_ <= 0) {
        currentMatches_.clear();
        hasRunMatch_ = false;
        return;
    }
    currentMatches_ = sys_.findMatches(selectedLostId_);
    hasRunMatch_ = true;
}

void MainWindow::switchPage(NavPage page) {
    currentPage_ = page;
    scrollY_ = 0;
    if (page == NavPage::SmartMatching) {
        refreshMatchingCombo();
        if (selectedLostId_ > 0) {
            runMatchingForSelected();
        }
    }
    layoutChildControls();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::showToast(const std::string& message, bool isError) {
    toastText_ = toWide(message);
    toastIsError_ = isError;
    toastVisible_ = true;
    SetTimer(hwnd_, TIMER_TOAST, 3600, nullptr);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::onCommand(WPARAM wParam, LPARAM lParam) {
    const int id = LOWORD(wParam);
    const int code = HIWORD(wParam);
    if (id == IDC_GLOBAL_SEARCH && code == EN_CHANGE) {
        searchQuery_ = toUtf8(getEditString(edGlobalSearch_));
        if (!searchQuery_.empty() &&
            currentPage_ != NavPage::AllReports &&
            currentPage_ != NavPage::LostItems &&
            currentPage_ != NavPage::FoundItems) {
            currentPage_ = NavPage::AllReports;
            scrollY_ = 0;
            layoutChildControls();
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
    } else if (id == IDC_MATCH_COMBO && code == CBN_SELCHANGE) {
        const int idx = static_cast<int>(SendMessageW(cbMatchLost_, CB_GETCURSEL, 0, 0));
        if (idx >= 0 && idx < static_cast<int>(matchComboLostIds_.size())) {
            selectedLostId_ = matchComboLostIds_[static_cast<std::size_t>(idx)];
            runMatchingForSelected();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }
    (void)lParam;
}

void MainWindow::onMouseMove(int x, int y) {
    int newHover = -1;
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    for (int i = static_cast<int>(hitBoxes_.size()) - 1; i >= 0; --i) {
        if (pointInRect(hitBoxes_[static_cast<std::size_t>(i)].rect, fx, fy)) {
            newHover = i;
            break;
        }
    }
    SetCursor(LoadCursorW(nullptr, newHover >= 0 ? IDC_HAND : IDC_ARROW));
    if (newHover != hoveredIndex_) {
        hoveredIndex_ = newHover;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::onLButtonDown(int x, int y) {
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    for (int i = static_cast<int>(hitBoxes_.size()) - 1; i >= 0; --i) {
        const auto& hb = hitBoxes_[static_cast<std::size_t>(i)];
        if (pointInRect(hb.rect, fx, fy) && hb.onClick) {
            auto action = hb.onClick;
            action();
            return;
        }
    }
}

void MainWindow::onMouseWheel(short delta) {
    const int step = Si(48);
    int next = scrollY_ - (delta / WHEEL_DELTA) * step;
    next = std::max(0, std::min(maxScrollY_, next));
    if (next != scrollY_) {
        scrollY_ = next;
        layoutChildControls();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::openNewReportDialog(ReportType defaultType) {
    int createdId = 0;
    if (ShowReportFormDialog(hwnd_, sys_, false, nullptr, defaultType, &createdId)) {
        showToast("Created report #" + std::to_string(createdId));
        if (currentPage_ == NavPage::SmartMatching) {
            refreshMatchingCombo();
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::openReportDetails(int reportId) {
    std::string msg;
    const DetailsResult res = ShowReportDetailsDialog(hwnd_, sys_, reportId, msg);
    if (!msg.empty()) {
        showToast(msg);
    }
    if (res == DetailsResult::FindMatchesForReport) {
        selectedLostId_ = reportId;
        switchPage(NavPage::SmartMatching);
        return;
    }
    if (res == DetailsResult::SubmitClaimForReport) {
        openSubmitClaim(reportId);
        return;
    }
    if (res == DetailsResult::Modified || res == DetailsResult::Deleted) {
        if (currentPage_ == NavPage::SmartMatching) {
            refreshMatchingCombo();
            runMatchingForSelected();
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::openEditReport(int reportId) {
    const Report* r = sys_.searchById(reportId);
    if (!r) return;
    if (ShowReportFormDialog(hwnd_, sys_, true, r, r->getType())) {
        showToast("Updated report #" + std::to_string(reportId));
        if (currentPage_ == NavPage::SmartMatching) {
            refreshMatchingCombo();
            runMatchingForSelected();
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::deleteReportWithConfirm(int reportId) {
    const Report* r = sys_.searchById(reportId);
    if (!r) return;
    const int ans = MessageBoxW(
        hwnd_,
        (L"Delete Report #" + std::to_wstring(reportId) + L" (" +
         toWide(r->getItemName()) + L")?\nYou can undo this action later.")
            .c_str(),
        L"Confirm Delete",
        MB_YESNO | MB_ICONWARNING);
    if (ans != IDYES) return;

    std::string err;
    if (sys_.deleteReport(reportId, err)) {
        sys_.saveData();
        showToast("Deleted report #" + std::to_string(reportId));
        if (currentPage_ == NavPage::SmartMatching) {
            refreshMatchingCombo();
            runMatchingForSelected();
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
    } else {
        showToast(err, true);
    }
}

void MainWindow::openSubmitClaim(int preselectedId) {
    std::string msg;
    if (ShowClaimFormDialog(hwnd_, sys_, preselectedId, msg)) {
        showToast(msg);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void MainWindow::openReviewNextClaim() {
    std::string msg;
    if (ShowClaimReviewDialog(hwnd_, sys_, msg)) {
        showToast(msg);
        if (currentPage_ == NavPage::SmartMatching) {
            runMatchingForSelected();
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
    } else if (!msg.empty()) {
        showToast(msg, true);
    }
}

std::vector<Report> MainWindow::getFilteredSortedReports(int fixedTypeFilter) const {
    const int effectiveType = (fixedTypeFilter != -1) ? fixedTypeFilter : typeFilter_;
    std::vector<Report> list = sys_.searchReports(searchQuery_, effectiveType, statusFilter_);

    std::sort(list.begin(), list.end(), [this](const Report& a, const Report& b) {
        switch (sortOrder_) {
            case SortOrder::NewestId:
                return a.getId() > b.getId();
            case SortOrder::OldestId:
                return a.getId() < b.getId();
            case SortOrder::ItemName:
                return Report::toLower(a.getItemName()) < Report::toLower(b.getItemName());
            case SortOrder::DateDesc:
                if (a.getDate() != b.getDate()) return a.getDate() > b.getDate();
                return a.getId() > b.getId();
        }
        return a.getId() > b.getId();
    });
    return list;
}

Gdiplus::Image* MainWindow::getCachedPhoto(const std::string& storedPath) {
    if (storedPath.empty()) return nullptr;
    auto it = photoCache_.find(storedPath);
    if (it != photoCache_.end()) {
        return it->second.get();
    }
    const std::string resolved = sys_.resolvePhotoPath(storedPath);
    auto img = std::make_unique<Gdiplus::Image>(toWide(resolved).c_str());
    if (img->GetLastStatus() != Gdiplus::Ok) {
        photoCache_[storedPath] = nullptr;
        return nullptr;
    }
    Gdiplus::Image* raw = img.get();
    photoCache_[storedPath] = std::move(img);
    return raw;
}

void MainWindow::drawButtonBox(Gdiplus::Graphics& g,
                               const Gdiplus::RectF& rect,
                               const std::wstring& label,
                               bool primary,
                               bool enabled,
                               IconKind* icon,
                               std::function<void()> onClick) {
    const int idx = static_cast<int>(hitBoxes_.size());
    const bool hovered = enabled && (idx == hoveredIndex_);

    Gdiplus::Color bg, fg, border;
    if (!enabled) {
        bg = Colors::SurfaceAlt;
        fg = Colors::TextMuted;
        border = Colors::Border;
    } else if (primary) {
        bg = hovered ? Colors::PrimaryHover : Colors::Primary;
        fg = Colors::Surface;
        border = bg;
    } else {
        bg = hovered ? Colors::SurfaceAlt : Colors::Surface;
        fg = Colors::TextPrimary;
        border = hovered ? Colors::BorderStrong : Colors::Border;
    }

    const float radius = S(8.0f);
    fillRoundRect(g, rect, radius, bg);
    strokeRoundRect(g, rect, radius, border, 1.0f);

    Gdiplus::Font btnFont(L"Segoe UI", 9.5f, primary ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
                          Gdiplus::UnitPoint);
    Gdiplus::SolidBrush textBrush(fg);
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);

    Gdiplus::RectF textRect = rect;
    if (icon != nullptr) {
        const float iconSz = S(13.0f);
        const float iconX = rect.X + S(12.0f);
        const float iconY = rect.Y + (rect.Height - iconSz) * 0.5f;
        drawIcon(g, *icon, iconX, iconY, iconSz, fg);
        textRect.X += S(18.0f);
        textRect.Width -= S(22.0f);
    }

    g.DrawString(label.c_str(), -1, &btnFont, textRect, &sf, &textBrush);

    if (enabled && onClick) {
        hitBoxes_.push_back({rect, std::move(onClick), label});
    }
}

void MainWindow::onPaint() {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd_, &ps);

    HDC memDc = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, clientW_, clientH_);
    HGDIOBJ oldBmp = SelectObject(memDc, memBmp);

    {
        Gdiplus::Graphics g(memDc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.Clear(Colors::WindowBg);

        hitBoxes_.clear();

        const float sidebarW = S(236.0f);
        const float topBarH = S(64.0f);
        const float cw = static_cast<float>(clientW_);
        const float ch = static_cast<float>(clientH_);

        // Draw content first (clipped below topBar and right of sidebar)
        g.SetClip(Gdiplus::RectF(sidebarW, topBarH, cw - sidebarW, ch - topBarH));
        drawContent(g, sidebarW, topBarH, cw - sidebarW, ch - topBarH);
        g.ResetClip();

        // Draw top bar & sidebar on top so scrolled content stays underneath cleanly
        drawTopBar(g, sidebarW, cw - sidebarW, topBarH);
        drawSidebar(g, sidebarW, ch);
        drawToast(g, cw, ch);
    }

    BitBlt(hdc, 0, 0, clientW_, clientH_, memDc, 0, 0, SRCCOPY);
    SelectObject(memDc, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDc);
    EndPaint(hwnd_, &ps);
}

void MainWindow::drawSidebar(Gdiplus::Graphics& g, float w, float h) {
    Gdiplus::SolidBrush sbBg(Colors::Surface);
    g.FillRectangle(&sbBg, 0.0f, 0.0f, w, h);
    Gdiplus::Pen borderPen(Colors::Border, 1.0f);
    g.DrawLine(&borderPen, w - 1.0f, 0.0f, w - 1.0f, h);

    // Brand block
    Gdiplus::RectF logoBox(S(20.0f), S(16.0f), S(32.0f), S(32.0f));
    fillRoundRect(g, logoBox, S(8.0f), Colors::Primary);
    drawIcon(g, IconKind::Brand, logoBox.X + S(6.0f), logoBox.Y + S(6.0f), S(20.0f), Colors::Surface);

    Gdiplus::Font brandF(L"Segoe UI", 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font subF(L"Segoe UI", 7.2f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::SolidBrush textP(Colors::TextPrimary);
    Gdiplus::SolidBrush textM(Colors::TextMuted);
    g.DrawString(L"CampusFind", -1, &brandF, Gdiplus::PointF(S(60.0f), S(14.0f)), &textP);
    g.DrawString(L"LOST & FOUND MANAGER", -1, &subF, Gdiplus::PointF(S(61.0f), S(35.0f)), &textM);

    g.DrawLine(&borderPen, S(16.0f), S(64.0f), w - S(16.0f), S(64.0f));

    const DashboardStats stats = sys_.getDashboardStats();

    Gdiplus::Font groupF(L"Segoe UI", 8.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font navF(L"Segoe UI", 9.8f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
    Gdiplus::Font navBoldF(L"Segoe UI", 9.8f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font badgeF(L"Segoe UI", 8.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);

    float y = S(82.0f);
    auto drawGroup = [&](const wchar_t* title) {
        g.DrawString(title, -1, &groupF, Gdiplus::PointF(S(20.0f), y), &textM);
        y += S(24.0f);
    };

    auto drawNavItem = [&](const wchar_t* label, IconKind icon, bool active,
                           int badgeCount, std::function<void()> onClick) {
        Gdiplus::RectF itemRect(S(14.0f), y, w - S(28.0f), S(38.0f));
        const int idx = static_cast<int>(hitBoxes_.size());
        const bool hovered = (idx == hoveredIndex_);

        if (active) {
            fillRoundRect(g, itemRect, S(9.0f), Colors::Primary);
        } else if (hovered) {
            fillRoundRect(g, itemRect, S(9.0f), Colors::SurfaceAlt);
        }

        const Gdiplus::Color fg = active ? Colors::Surface : Colors::TextSecondary;
        drawIcon(g, icon, itemRect.X + S(12.0f), itemRect.Y + S(11.0f), S(16.0f), fg);

        Gdiplus::SolidBrush labelBrush(active ? Colors::Surface : Colors::TextPrimary);
        Gdiplus::StringFormat sf;
        sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        Gdiplus::RectF textR(itemRect.X + S(38.0f), itemRect.Y, itemRect.Width - S(46.0f), itemRect.Height);
        g.DrawString(label, -1, active ? &navBoldF : &navF, textR, &sf, &labelBrush);

        if (badgeCount > 0) {
            Gdiplus::RectF br(itemRect.X + itemRect.Width - S(34.0f), itemRect.Y + S(9.0f),
                              S(24.0f), S(20.0f));
            drawPill(g, br, std::to_wstring(badgeCount), badgeF,
                     active ? Colors::Surface : Colors::LostBg,
                     active ? Colors::Primary : Colors::LostText,
                     active ? Colors::Surface : Colors::LostBorder);
        }

        hitBoxes_.push_back({itemRect, std::move(onClick), label});
        y += S(42.0f);
    };

    drawGroup(L"DASHBOARD");
    drawNavItem(L"Overview", IconKind::Dashboard, currentPage_ == NavPage::Overview, 0,
                [this]() { switchPage(NavPage::Overview); });

    y += S(10.0f);
    drawGroup(L"MANAGEMENT");
    drawNavItem(L"All Reports", IconKind::AllReports, currentPage_ == NavPage::AllReports, 0,
                [this]() { switchPage(NavPage::AllReports); });
    drawNavItem(L"Lost Items", IconKind::Lost, currentPage_ == NavPage::LostItems, 0,
                [this]() { switchPage(NavPage::LostItems); });
    drawNavItem(L"Found Items", IconKind::Found, currentPage_ == NavPage::FoundItems, 0,
                [this]() { switchPage(NavPage::FoundItems); });
    drawNavItem(L"Smart Matching", IconKind::Matching, currentPage_ == NavPage::SmartMatching, 0,
                [this]() { switchPage(NavPage::SmartMatching); });
    drawNavItem(L"Claims Queue", IconKind::Claims, currentPage_ == NavPage::ClaimsQueue,
                stats.pendingClaims, [this]() { switchPage(NavPage::ClaimsQueue); });

    y += S(10.0f);
    drawGroup(L"SYSTEM");
    drawNavItem(L"About", IconKind::About, currentPage_ == NavPage::About, 0,
                [this]() { switchPage(NavPage::About); });
    drawNavItem(L"Exit", IconKind::Exit, false, 0,
                [this]() { DestroyWindow(hwnd_); });
}

void MainWindow::drawTopBar(Gdiplus::Graphics& g, float x, float w, float h) {
    Gdiplus::SolidBrush bg(Colors::Surface);
    g.FillRectangle(&bg, x, 0.0f, w, h);
    Gdiplus::Pen borderPen(Colors::Border, 1.0f);
    g.DrawLine(&borderPen, x, h - 1.0f, x + w, h - 1.0f);

    std::wstring pageTitle = L"Dashboard";
    switch (currentPage_) {
        case NavPage::Overview: pageTitle = L"Dashboard  /  Overview"; break;
        case NavPage::AllReports: pageTitle = L"Management  /  All Reports"; break;
        case NavPage::LostItems: pageTitle = L"Management  /  Lost Items"; break;
        case NavPage::FoundItems: pageTitle = L"Management  /  Found Items"; break;
        case NavPage::SmartMatching: pageTitle = L"Management  /  Smart Matching"; break;
        case NavPage::ClaimsQueue: pageTitle = L"Management  /  Claims Queue"; break;
        case NavPage::About: pageTitle = L"System  /  About"; break;
    }

    Gdiplus::Font crumbF(L"Segoe UI", 10.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::SolidBrush textP(Colors::TextPrimary);
    Gdiplus::StringFormat sf;
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    g.DrawString(pageTitle.c_str(), -1, &crumbF,
                 Gdiplus::RectF(x + S(28.0f), 0.0f, S(280.0f), h), &sf, &textP);

    // Search pill background around edGlobalSearch_
    const float rightControlsW = S(320.0f);
    const float searchW = std::max(S(180.0f), std::min(S(320.0f), w - rightControlsW - S(220.0f)));
    const float searchX = x + w - rightControlsW - searchW - S(20.0f);
    const float searchY = (h - S(34.0f)) * 0.5f;
    Gdiplus::RectF searchPill(searchX, searchY, searchW, S(34.0f));
    fillRoundRect(g, searchPill, S(9.0f), Colors::SurfaceAlt);
    strokeRoundRect(g, searchPill, S(9.0f), Colors::Border, 1.0f);
    drawIcon(g, IconKind::Search, searchX + S(10.0f), searchY + S(10.0f), S(14.0f), Colors::TextMuted);

    // Undo / Redo / + New Report
    float bx = x + w - S(320.0f);
    const float by = (h - S(34.0f)) * 0.5f;

    IconKind undoIco = IconKind::Undo;
    drawButtonBox(g, Gdiplus::RectF(bx, by, S(82.0f), S(34.0f)), L"Undo",
                  false, sys_.canUndo(), &undoIco, [this]() {
                      std::string desc;
                      if (sys_.undo(desc)) {
                          sys_.saveData();
                          showToast(desc);
                          if (currentPage_ == NavPage::SmartMatching) {
                              refreshMatchingCombo();
                              runMatchingForSelected();
                          }
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      }
                  });
    bx += S(90.0f);

    IconKind redoIco = IconKind::Redo;
    drawButtonBox(g, Gdiplus::RectF(bx, by, S(82.0f), S(34.0f)), L"Redo",
                  false, sys_.canRedo(), &redoIco, [this]() {
                      std::string desc;
                      if (sys_.redo(desc)) {
                          sys_.saveData();
                          showToast(desc);
                          if (currentPage_ == NavPage::SmartMatching) {
                              refreshMatchingCombo();
                              runMatchingForSelected();
                          }
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      }
                  });
    bx += S(92.0f);

    IconKind plusIco = IconKind::Plus;
    drawButtonBox(g, Gdiplus::RectF(bx, by, S(118.0f), S(34.0f)), L"New Report",
                  true, true, &plusIco, [this]() {
                      ReportType defType = (currentPage_ == NavPage::FoundItems)
                          ? ReportType::Found : ReportType::Lost;
                      openNewReportDialog(defType);
                  });
}

void MainWindow::drawContent(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    const float padX = S(28.0f);
    const float startY = y + S(24.0f) - static_cast<float>(scrollY_);
    const float contentW = w - padX * 2.0f;

    switch (currentPage_) {
        case NavPage::Overview: drawOverviewPage(g, x + padX, startY, contentW); break;
        case NavPage::AllReports:
        case NavPage::LostItems:
        case NavPage::FoundItems: drawReportsPage(g, x + padX, startY, contentW); break;
        case NavPage::SmartMatching: drawMatchingPage(g, x + padX, startY, contentW); break;
        case NavPage::ClaimsQueue: drawClaimsPage(g, x + padX, startY, contentW); break;
        case NavPage::About: drawAboutPage(g, x + padX, startY, contentW); break;
    }

    (void)h;
}

void MainWindow::drawOverviewPage(Gdiplus::Graphics& g, float x, float y, float w) {
    Gdiplus::Font h1F(L"Segoe UI", 18.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font subF(L"Segoe UI", 10.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
    Gdiplus::Font cardLblF(L"Segoe UI", 9.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
    Gdiplus::Font cardValF(L"Segoe UI", 22.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font cardTitleF(L"Segoe UI", 12.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font pillF(L"Segoe UI", 8.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font tblHdrF(L"Segoe UI", 8.8f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font tblF(L"Segoe UI", 9.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);

    Gdiplus::SolidBrush textP(Colors::TextPrimary);
    Gdiplus::SolidBrush textS(Colors::TextSecondary);
    Gdiplus::SolidBrush textM(Colors::TextMuted);

    g.DrawString(L"Dashboard", -1, &h1F, Gdiplus::PointF(x, y), &textP);
    g.DrawString(L"Welcome to CampusFind. Here is your campus lost & found overview.", -1, &subF,
                 Gdiplus::PointF(x, y + S(32.0f)), &textS);

    const DashboardStats stats = sys_.getDashboardStats();

    if (stats.totalReports == 0) {
        drawButtonBox(g, Gdiplus::RectF(x + w - S(286.0f), y + S(8.0f), S(146.0f), S(34.0f)),
                      L"Load Demo Data", false, true, nullptr, [this]() {
                          const int added = sys_.loadSampleDemoData();
                          showToast("Loaded " + std::to_string(added) + " sample campus reports");
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      });
    }
    IconKind plusIco = IconKind::Plus;
    drawButtonBox(g, Gdiplus::RectF(x + w - S(130.0f), y + S(8.0f), S(130.0f), S(34.0f)),
                  L"New Report", true, true, &plusIco, [this]() {
                      openNewReportDialog(ReportType::Lost);
                  });

    // 4 Summary Cards
    const float cardsY = y + S(70.0f);
    const float gap = S(16.0f);
    const float cardW = (w - gap * 3.0f) / 4.0f;
    const float cardH = S(124.0f);

    struct StatCardSpec {
        const wchar_t* label;
        int value;
        std::wstring pill;
        IconKind icon;
        Gdiplus::Color iconBg;
        Gdiplus::Color iconFg;
        Gdiplus::Color pillBg;
        Gdiplus::Color pillFg;
        Gdiplus::Color pillBorder;
        NavPage targetPage;
    };

    const StatCardSpec cards[4] = {
        {L"Total Reports", stats.totalReports,
         std::to_wstring(stats.totalReports - stats.resolvedReports) + L" Active",
         IconKind::AllReports, Colors::PurpleBg, Colors::PurpleText,
         Colors::PrimarySoft, Colors::Primary, Colors::PrimarySoftBorder, NavPage::AllReports},
        {L"Lost Items", stats.lostReports,
         std::to_wstring(stats.activeLostReports) + L" Unresolved",
         IconKind::Lost, Colors::LostBg, Colors::LostText,
         Colors::LostBg, Colors::LostText, Colors::LostBorder, NavPage::LostItems},
        {L"Found Items", stats.foundReports,
         std::to_wstring(stats.activeFoundReports) + L" Available",
         IconKind::Found, Colors::ActiveBg, Colors::ActiveText,
         Colors::ActiveBg, Colors::ActiveText, Colors::ActiveBorder, NavPage::FoundItems},
        {L"Pending Claims", stats.pendingClaims,
         L"FIFO Queue",
         IconKind::Claims, Colors::AmberBg, Colors::AmberText,
         Colors::AmberBg, Colors::AmberText, Colors::AmberBorder, NavPage::ClaimsQueue}
    };

    for (int i = 0; i < 4; ++i) {
        Gdiplus::RectF cr(x + i * (cardW + gap), cardsY, cardW, cardH);
        drawCard(g, cr, S(12.0f));

        Gdiplus::RectF iconBox(cr.X + S(18.0f), cr.Y + S(16.0f), S(34.0f), S(34.0f));
        fillRoundRect(g, iconBox, S(9.0f), cards[i].iconBg);
        drawIcon(g, cards[i].icon, iconBox.X + S(9.0f), iconBox.Y + S(9.0f), S(16.0f), cards[i].iconFg);

        g.DrawString(cards[i].label, -1, &cardLblF,
                     Gdiplus::PointF(cr.X + S(18.0f), cr.Y + S(58.0f)), &textS);
        g.DrawString(std::to_wstring(cards[i].value).c_str(), -1, &cardValF,
                     Gdiplus::PointF(cr.X + S(17.0f), cr.Y + S(78.0f)), &textP);

        const float pw = S(86.0f);
        drawPill(g, Gdiplus::RectF(cr.X + cr.Width - pw - S(16.0f), cr.Y + S(86.0f), pw, S(24.0f)),
                 cards[i].pill, pillF, cards[i].pillBg, cards[i].pillFg, cards[i].pillBorder);

        const NavPage target = cards[i].targetPage;
        hitBoxes_.push_back({cr, [this, target]() { switchPage(target); }, cards[i].label});
    }

    // Lower 2-column area
    const float lowerY = cardsY + cardH + S(20.0f);
    const float leftW = w * 0.64f;
    const float rightW = w - leftW - S(18.0f);
    const float panelH = S(390.0f);

    // Left panel: Recent Reports
    Gdiplus::RectF leftCard(x, lowerY, leftW, panelH);
    drawCard(g, leftCard, S(12.0f));
    g.DrawString(L"Recent Reports", -1, &cardTitleF,
                 Gdiplus::PointF(leftCard.X + S(20.0f), leftCard.Y + S(18.0f)), &textP);
    g.DrawString(L"Latest lost & found submissions", -1, &cardLblF,
                 Gdiplus::PointF(leftCard.X + S(20.0f), leftCard.Y + S(40.0f)), &textS);

    drawButtonBox(g, Gdiplus::RectF(leftCard.X + leftW - S(94.0f), leftCard.Y + S(18.0f),
                                    S(76.0f), S(30.0f)),
                  L"View All", false, true, nullptr, [this]() { switchPage(NavPage::AllReports); });

    std::vector<Report> recent = sys_.getAllReports();
    std::reverse(recent.begin(), recent.end());
    if (recent.size() > 6) recent.resize(6);

    if (recent.empty()) {
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(L"No reports recorded yet.", -1, &cardTitleF,
                     Gdiplus::RectF(leftCard.X, leftCard.Y + S(140.0f), leftW, S(28.0f)), &sf, &textS);
        g.DrawString(L"Create your first report or load the sample campus dataset to explore Smart Matching.",
                     -1, &subF,
                     Gdiplus::RectF(leftCard.X + S(40.0f), leftCard.Y + S(172.0f), leftW - S(80.0f), S(40.0f)),
                     &sf, &textM);
        drawButtonBox(g, Gdiplus::RectF(leftCard.X + leftW * 0.5f - S(156.0f), leftCard.Y + S(226.0f),
                                        S(148.0f), S(34.0f)),
                      L"Create First Report", true, true, nullptr,
                      [this]() { openNewReportDialog(ReportType::Lost); });
        drawButtonBox(g, Gdiplus::RectF(leftCard.X + leftW * 0.5f + S(8.0f), leftCard.Y + S(226.0f),
                                        S(148.0f), S(34.0f)),
                      L"Load Sample Data", false, true, nullptr, [this]() {
                          const int added = sys_.loadSampleDemoData();
                          showToast("Loaded " + std::to_string(added) + " sample campus reports");
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      });
    } else {
        float ry = leftCard.Y + S(74.0f);
        Gdiplus::SolidBrush hdrBg(Colors::SurfaceAlt);
        g.FillRectangle(&hdrBg, leftCard.X + 1.0f, ry, leftW - 2.0f, S(32.0f));
        Gdiplus::Pen sepPen(Colors::Border, 1.0f);
        g.DrawLine(&sepPen, leftCard.X, ry + S(32.0f), leftCard.X + leftW, ry + S(32.0f));

        g.DrawString(L"ID", -1, &tblHdrF, Gdiplus::PointF(leftCard.X + S(18.0f), ry + S(8.0f)), &textS);
        g.DrawString(L"ITEM", -1, &tblHdrF, Gdiplus::PointF(leftCard.X + S(74.0f), ry + S(8.0f)), &textS);
        g.DrawString(L"TYPE", -1, &tblHdrF, Gdiplus::PointF(leftCard.X + leftW * 0.54f, ry + S(8.0f)), &textS);
        g.DrawString(L"DATE", -1, &tblHdrF, Gdiplus::PointF(leftCard.X + leftW * 0.69f, ry + S(8.0f)), &textS);
        g.DrawString(L"STATUS", -1, &tblHdrF, Gdiplus::PointF(leftCard.X + leftW * 0.84f, ry + S(8.0f)), &textS);
        ry += S(34.0f);

        Gdiplus::StringFormat rowSf;
        rowSf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        rowSf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);

        for (const auto& r : recent) {
            Gdiplus::RectF rowR(leftCard.X + S(6.0f), ry, leftW - S(12.0f), S(44.0f));
            const int hbIdx = static_cast<int>(hitBoxes_.size());
            if (hbIdx == hoveredIndex_) {
                fillRoundRect(g, rowR, S(6.0f), Colors::SurfaceAlt);
            }
            g.DrawString((L"#" + std::to_wstring(r.getId())).c_str(), -1, &tblHdrF,
                         Gdiplus::RectF(leftCard.X + S(18.0f), ry, S(50.0f), S(44.0f)), &rowSf, &textS);
            g.DrawString(toWide(r.getItemName()).c_str(), -1, &tblF,
                         Gdiplus::RectF(leftCard.X + S(74.0f), ry, leftW * 0.54f - S(82.0f), S(44.0f)),
                         &rowSf, &textP);

            const bool isLost = (r.getType() == ReportType::Lost);
            drawPill(g, Gdiplus::RectF(leftCard.X + leftW * 0.54f, ry + S(11.0f), S(62.0f), S(22.0f)),
                     isLost ? L"Lost" : L"Found", pillF,
                     isLost ? Colors::LostBg : Colors::FoundBg,
                     isLost ? Colors::LostText : Colors::FoundText,
                     isLost ? Colors::LostBorder : Colors::FoundBorder);

            g.DrawString(toWide(r.getDate()).c_str(), -1, &tblF,
                         Gdiplus::RectF(leftCard.X + leftW * 0.69f, ry, S(92.0f), S(44.0f)), &rowSf, &textS);

            const bool isAct = (r.getStatus() == ReportStatus::Active);
            drawPill(g, Gdiplus::RectF(leftCard.X + leftW * 0.84f, ry + S(11.0f), S(74.0f), S(22.0f)),
                     isAct ? L"Active" : L"Resolved", pillF,
                     isAct ? Colors::ActiveBg : Colors::ResolvedBg,
                     isAct ? Colors::ActiveText : Colors::ResolvedText,
                     isAct ? Colors::ActiveBorder : Colors::ResolvedBorder);

            g.DrawLine(&sepPen, leftCard.X + S(14.0f), ry + S(44.0f),
                       leftCard.X + leftW - S(14.0f), ry + S(44.0f));

            const int repId = r.getId();
            hitBoxes_.push_back({rowR, [this, repId]() { openReportDetails(repId); }, L"View Report"});
            ry += S(45.0f);
        }
    }

    // Right panel: Quick Actions + Resolution Progress
    Gdiplus::RectF rightCard(x + leftW + S(18.0f), lowerY, rightW, panelH);
    drawCard(g, rightCard, S(12.0f));
    g.DrawString(L"Quick Actions", -1, &cardTitleF,
                 Gdiplus::PointF(rightCard.X + S(20.0f), rightCard.Y + S(18.0f)), &textP);
    g.DrawString(L"Jump directly to common workflows", -1, &cardLblF,
                 Gdiplus::PointF(rightCard.X + S(20.0f), rightCard.Y + S(40.0f)), &textS);

    struct QuickAct {
        const wchar_t* title;
        const wchar_t* desc;
        IconKind icon;
        Gdiplus::Color bg;
        Gdiplus::Color fg;
        std::function<void()> fn;
    };

    const QuickAct actions[4] = {
        {L"Report Lost Item", L"Log a missing item for matching", IconKind::Lost,
         Colors::LostBg, Colors::LostText, [this]() { openNewReportDialog(ReportType::Lost); }},
        {L"Report Found Item", L"Register an item turned in", IconKind::Found,
         Colors::FoundBg, Colors::FoundText, [this]() { openNewReportDialog(ReportType::Found); }},
        {L"Find Matches", L"Score Lost vs Active Found items", IconKind::Matching,
         Colors::PurpleBg, Colors::PurpleText, [this]() { switchPage(NavPage::SmartMatching); }},
        {L"Review Claims", L"Verify ownership in FIFO queue", IconKind::Claims,
         Colors::AmberBg, Colors::AmberText, [this]() { switchPage(NavPage::ClaimsQueue); }}
    };

    float qy = rightCard.Y + S(74.0f);
    for (int i = 0; i < 4; ++i) {
        Gdiplus::RectF ar(rightCard.X + S(16.0f), qy, rightW - S(32.0f), S(54.0f));
        const int idx = static_cast<int>(hitBoxes_.size());
        fillRoundRect(g, ar, S(9.0f), (idx == hoveredIndex_) ? Colors::PrimarySoft : Colors::SurfaceAlt);
        strokeRoundRect(g, ar, S(9.0f), (idx == hoveredIndex_) ? Colors::PrimarySoftBorder : Colors::Border, 1.0f);

        Gdiplus::RectF ib(ar.X + S(12.0f), ar.Y + S(11.0f), S(32.0f), S(32.0f));
        fillRoundRect(g, ib, S(8.0f), actions[i].bg);
        drawIcon(g, actions[i].icon, ib.X + S(8.0f), ib.Y + S(8.0f), S(16.0f), actions[i].fg);

        g.DrawString(actions[i].title, -1, &tblHdrF,
                     Gdiplus::PointF(ar.X + S(54.0f), ar.Y + S(10.0f)), &textP);
        g.DrawString(actions[i].desc, -1, &cardLblF,
                     Gdiplus::PointF(ar.X + S(54.0f), ar.Y + S(28.0f)), &textS);

        hitBoxes_.push_back({ar, actions[i].fn, actions[i].title});
        qy += S(62.0f);
    }

    // Real resolution progress bar at bottom of Quick Actions card
    const float barY = qy + S(8.0f);
    const float ratio = stats.totalReports > 0
        ? static_cast<float>(stats.resolvedReports) / static_cast<float>(stats.totalReports)
        : 0.0f;
    std::wstring resLabel = L"Resolved Reports: " + std::to_wstring(stats.resolvedReports) +
                            L" / " + std::to_wstring(stats.totalReports);
    g.DrawString(resLabel.c_str(), -1, &tblHdrF,
                 Gdiplus::PointF(rightCard.X + S(18.0f), barY), &textS);
    Gdiplus::RectF track(rightCard.X + S(18.0f), barY + S(22.0f), rightW - S(36.0f), S(10.0f));
    fillRoundRect(g, track, S(5.0f), Colors::ResolvedBg);
    if (ratio > 0.0f) {
        Gdiplus::RectF fill(track.X, track.Y, std::max(S(10.0f), track.Width * ratio), track.Height);
        fillRoundRect(g, fill, S(5.0f), Colors::Primary);
    }

    const float totalContentH = (lowerY + panelH + S(28.0f)) - y;
    const float viewportH = static_cast<float>(clientH_) - S(64.0f) - S(24.0f);
    maxScrollY_ = std::max(0, static_cast<int>(totalContentH - viewportH));
}

void MainWindow::drawReportsPage(Gdiplus::Graphics& g, float x, float y, float w) {
    const int fixedType = (currentPage_ == NavPage::LostItems) ? 0
                        : (currentPage_ == NavPage::FoundItems) ? 1 : -1;

    Gdiplus::Font h1F(L"Segoe UI", 17.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font subF(L"Segoe UI", 9.8f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
    Gdiplus::Font pillF(L"Segoe UI", 8.8f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font tblHdrF(L"Segoe UI", 8.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font tblF(L"Segoe UI", 9.2f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
    Gdiplus::SolidBrush textP(Colors::TextPrimary);
    Gdiplus::SolidBrush textS(Colors::TextSecondary);

    const wchar_t* title = (fixedType == 0) ? L"Lost Items"
                         : (fixedType == 1) ? L"Found Items" : L"All Reports";
    const wchar_t* subtitle = (fixedType == 0)
        ? L"Track missing campus items and launch Smart Matching."
        : (fixedType == 1)
            ? L"Manage found items turned in and review claims."
            : L"Browse, search, filter, edit, or remove any report.";

    g.DrawString(title, -1, &h1F, Gdiplus::PointF(x, y), &textP);
    g.DrawString(subtitle, -1, &subF, Gdiplus::PointF(x, y + S(30.0f)), &textS);

    IconKind plusIco = IconKind::Plus;
    drawButtonBox(g, Gdiplus::RectF(x + w - S(132.0f), y + S(6.0f), S(132.0f), S(34.0f)),
                  fixedType == 1 ? L"Report Found" : L"New Report", true, true, &plusIco,
                  [this, fixedType]() {
                      openNewReportDialog(fixedType == 1 ? ReportType::Found : ReportType::Lost);
                  });

    // Filter toolbar card
    const float barY = y + S(64.0f);
    Gdiplus::RectF filterCard(x, barY, w, S(54.0f));
    drawCard(g, filterCard, S(10.0f));

    float fx = filterCard.X + S(14.0f);
    const float fy = filterCard.Y + S(12.0f);

    auto drawFilterChip = [&](const wchar_t* lbl, bool active, float cw, std::function<void()> fn) {
        Gdiplus::RectF cr(fx, fy, S(cw), S(30.0f));
        const int idx = static_cast<int>(hitBoxes_.size());
        const bool hov = (idx == hoveredIndex_);
        fillRoundRect(g, cr, S(8.0f),
                      active ? Colors::PrimarySoft : (hov ? Colors::SurfaceAlt : Colors::Surface));
        strokeRoundRect(g, cr, S(8.0f),
                        active ? Colors::Primary : Colors::Border, 1.0f);
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        Gdiplus::SolidBrush tb(active ? Colors::Primary : Colors::TextSecondary);
        g.DrawString(lbl, -1, &pillF, cr, &sf, &tb);
        hitBoxes_.push_back({cr, std::move(fn), lbl});
        fx += S(cw + 6.0f);
    };

    if (fixedType == -1) {
        drawFilterChip(L"All Types", typeFilter_ == -1, 76.0f,
                       [this]() { typeFilter_ = -1; InvalidateRect(hwnd_, nullptr, FALSE); });
        drawFilterChip(L"Lost", typeFilter_ == 0, 56.0f,
                       [this]() { typeFilter_ = 0; InvalidateRect(hwnd_, nullptr, FALSE); });
        drawFilterChip(L"Found", typeFilter_ == 1, 64.0f,
                       [this]() { typeFilter_ = 1; InvalidateRect(hwnd_, nullptr, FALSE); });
        fx += S(10.0f);
    }

    drawFilterChip(L"All Status", statusFilter_ == -1, 80.0f,
                   [this]() { statusFilter_ = -1; InvalidateRect(hwnd_, nullptr, FALSE); });
    drawFilterChip(L"Active", statusFilter_ == 0, 62.0f,
                   [this]() { statusFilter_ = 0; InvalidateRect(hwnd_, nullptr, FALSE); });
    drawFilterChip(L"Resolved", statusFilter_ == 1, 74.0f,
                   [this]() { statusFilter_ = 1; InvalidateRect(hwnd_, nullptr, FALSE); });

    // Sort toggle on the right of filter bar
    const wchar_t* sortLbl = L"Sort: Newest ID";
    switch (sortOrder_) {
        case SortOrder::NewestId: sortLbl = L"Sort: Newest ID"; break;
        case SortOrder::OldestId: sortLbl = L"Sort: Oldest ID"; break;
        case SortOrder::ItemName: sortLbl = L"Sort: Name A-Z"; break;
        case SortOrder::DateDesc: sortLbl = L"Sort: Date"; break;
    }
    drawButtonBox(g, Gdiplus::RectF(filterCard.X + w - S(156.0f), fy, S(142.0f), S(30.0f)),
                  sortLbl, false, true, nullptr, [this]() {
                      sortOrder_ = static_cast<SortOrder>((static_cast<int>(sortOrder_) + 1) % 4);
                      InvalidateRect(hwnd_, nullptr, FALSE);
                  });

    const std::vector<Report> rows = getFilteredSortedReports(fixedType);
    const float tblY = barY + S(68.0f);
    const float rowH = S(48.0f);
    const float hdrH = S(36.0f);
    const float tblH = rows.empty() ? S(210.0f) : hdrH + static_cast<float>(rows.size()) * rowH + S(12.0f);

    Gdiplus::RectF tblCard(x, tblY, w, tblH);
    drawCard(g, tblCard, S(12.0f));

    if (rows.empty()) {
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(searchQuery_.empty() ? L"No reports match this view." : L"No search results found.",
                     -1, &h1F, Gdiplus::RectF(x, tblY + S(58.0f), w, S(34.0f)), &sf, &textS);
        g.DrawString(L"Try clearing filters or create a new report.",
                     -1, &subF, Gdiplus::RectF(x, tblY + S(98.0f), w, S(24.0f)), &sf, &textS);
        drawButtonBox(g, Gdiplus::RectF(x + w * 0.5f - S(65.0f), tblY + S(136.0f), S(130.0f), S(34.0f)),
                      L"New Report", true, true, &plusIco,
                      [this, fixedType]() {
                          openNewReportDialog(fixedType == 1 ? ReportType::Found : ReportType::Lost);
                      });
    } else {
        Gdiplus::SolidBrush hdrBg(Colors::SurfaceAlt);
        g.FillRectangle(&hdrBg, tblCard.X + 1.0f, tblY + 1.0f, w - 2.0f, hdrH);
        Gdiplus::Pen sepPen(Colors::Border, 1.0f);
        g.DrawLine(&sepPen, tblCard.X, tblY + hdrH, tblCard.X + w, tblY + hdrH);

        const float cId = tblCard.X + S(16.0f);
        const float cName = tblCard.X + S(68.0f);
        const float cType = tblCard.X + w * 0.27f;
        const float cCat = tblCard.X + w * 0.36f;
        const float cCol = tblCard.X + w * 0.48f;
        const float cLoc = tblCard.X + w * 0.58f;
        const float cDate = tblCard.X + w * 0.72f;
        const float cStat = tblCard.X + w * 0.81f;
        const float cAct = tblCard.X + w - S(104.0f);

        g.DrawString(L"ID", -1, &tblHdrF, Gdiplus::PointF(cId, tblY + S(10.0f)), &textS);
        g.DrawString(L"ITEM NAME", -1, &tblHdrF, Gdiplus::PointF(cName, tblY + S(10.0f)), &textS);
        g.DrawString(L"TYPE", -1, &tblHdrF, Gdiplus::PointF(cType, tblY + S(10.0f)), &textS);
        g.DrawString(L"CATEGORY", -1, &tblHdrF, Gdiplus::PointF(cCat, tblY + S(10.0f)), &textS);
        g.DrawString(L"COLOUR", -1, &tblHdrF, Gdiplus::PointF(cCol, tblY + S(10.0f)), &textS);
        g.DrawString(L"LOCATION", -1, &tblHdrF, Gdiplus::PointF(cLoc, tblY + S(10.0f)), &textS);
        g.DrawString(L"DATE", -1, &tblHdrF, Gdiplus::PointF(cDate, tblY + S(10.0f)), &textS);
        g.DrawString(L"STATUS", -1, &tblHdrF, Gdiplus::PointF(cStat, tblY + S(10.0f)), &textS);
        g.DrawString(L"ACTIONS", -1, &tblHdrF, Gdiplus::PointF(cAct, tblY + S(10.0f)), &textS);

        Gdiplus::StringFormat cellSf;
        cellSf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        cellSf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        cellSf.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);

        float ry = tblY + hdrH;
        for (const auto& r : rows) {
            Gdiplus::RectF rowRect(tblCard.X + S(4.0f), ry, w - S(8.0f), rowH);
            const int rowIdx = static_cast<int>(hitBoxes_.size());
            if (rowIdx == hoveredIndex_) {
                fillRoundRect(g, rowRect, S(6.0f), Colors::SurfaceAlt);
            }

            g.DrawString((L"#" + std::to_wstring(r.getId())).c_str(), -1, &tblHdrF,
                         Gdiplus::RectF(cId, ry, S(48.0f), rowH), &cellSf, &textS);

            float nameX = cName;
            Gdiplus::Image* thumb = getCachedPhoto(r.getPhotoPath());
            if (thumb) {
                Gdiplus::RectF thumbR(cName, ry + S(9.0f), S(30.0f), S(30.0f));
                drawImageFit(g, thumb, thumbR, S(6.0f), Colors::SurfaceAlt, Colors::Border);
                nameX += S(38.0f);
            }
            g.DrawString(toWide(r.getItemName()).c_str(), -1, &tblF,
                         Gdiplus::RectF(nameX, ry, std::max(S(40.0f), cType - nameX - S(8.0f)), rowH),
                         &cellSf, &textP);

            const bool isLost = (r.getType() == ReportType::Lost);
            drawPill(g, Gdiplus::RectF(cType, ry + S(13.0f), S(56.0f), S(22.0f)),
                     isLost ? L"Lost" : L"Found", pillF,
                     isLost ? Colors::LostBg : Colors::FoundBg,
                     isLost ? Colors::LostText : Colors::FoundText,
                     isLost ? Colors::LostBorder : Colors::FoundBorder);

            g.DrawString(toWide(r.getCategory()).c_str(), -1, &tblF,
                         Gdiplus::RectF(cCat, ry, cCol - cCat - S(8.0f), rowH), &cellSf, &textS);
            g.DrawString(toWide(r.getColour().empty() ? "-" : r.getColour()).c_str(), -1, &tblF,
                         Gdiplus::RectF(cCol, ry, cLoc - cCol - S(8.0f), rowH), &cellSf, &textS);
            g.DrawString(toWide(r.getLocation().empty() ? "-" : r.getLocation()).c_str(), -1, &tblF,
                         Gdiplus::RectF(cLoc, ry, cDate - cLoc - S(8.0f), rowH), &cellSf, &textS);
            g.DrawString(toWide(r.getDate()).c_str(), -1, &tblF,
                         Gdiplus::RectF(cDate, ry, cStat - cDate - S(8.0f), rowH), &cellSf, &textS);

            const bool isAct = (r.getStatus() == ReportStatus::Active);
            drawPill(g, Gdiplus::RectF(cStat, ry + S(13.0f), S(68.0f), S(22.0f)),
                     isAct ? L"Active" : L"Resolved", pillF,
                     isAct ? Colors::ActiveBg : Colors::ResolvedBg,
                     isAct ? Colors::ActiveText : Colors::ResolvedText,
                     isAct ? Colors::ActiveBorder : Colors::ResolvedBorder);

            const int repId = r.getId();
            hitBoxes_.push_back({rowRect, [this, repId]() { openReportDetails(repId); }, L"Open Details"});

            // Row action icon buttons (View, Edit, Delete) — pushed AFTER rowRect so they take click priority!
            auto drawRowIconBtn = [&](float bx, IconKind ico, const Gdiplus::Color& col,
                                      std::function<void()> fn) {
                Gdiplus::RectF br(bx, ry + S(10.0f), S(28.0f), S(28.0f));
                const int bIdx = static_cast<int>(hitBoxes_.size());
                fillRoundRect(g, br, S(6.0f),
                              bIdx == hoveredIndex_ ? Colors::PrimarySoft : Colors::Surface);
                strokeRoundRect(g, br, S(6.0f), Colors::Border, 1.0f);
                drawIcon(g, ico, br.X + S(7.0f), br.Y + S(7.0f), S(14.0f), col);
                hitBoxes_.push_back({br, std::move(fn), L""});
            };

            drawRowIconBtn(cAct, IconKind::Eye, Colors::Primary,
                           [this, repId]() { openReportDetails(repId); });
            drawRowIconBtn(cAct + S(32.0f), IconKind::Edit, Colors::TextPrimary,
                           [this, repId]() { openEditReport(repId); });
            drawRowIconBtn(cAct + S(64.0f), IconKind::Trash, Colors::DangerText,
                           [this, repId]() { deleteReportWithConfirm(repId); });

            g.DrawLine(&sepPen, tblCard.X + S(12.0f), ry + rowH,
                       tblCard.X + w - S(12.0f), ry + rowH);
            ry += rowH;
        }
    }

    const float totalContentH = (tblY + tblH + S(28.0f)) - y;
    const float viewportH = static_cast<float>(clientH_) - S(64.0f) - S(24.0f);
    maxScrollY_ = std::max(0, static_cast<int>(totalContentH - viewportH));
}

void MainWindow::drawMatchingPage(Gdiplus::Graphics& g, float x, float y, float w) {
    Gdiplus::Font h1F(L"Segoe UI", 17.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font subF(L"Segoe UI", 9.8f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
    Gdiplus::Font lblF(L"Segoe UI", 9.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font cardTitleF(L"Segoe UI", 11.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font pillF(L"Segoe UI", 8.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::SolidBrush textP(Colors::TextPrimary);
    Gdiplus::SolidBrush textS(Colors::TextSecondary);

    g.DrawString(L"Smart Matching", -1, &h1F, Gdiplus::PointF(x, y), &textP);
    g.DrawString(L"Compare a lost report with active found reports and review ranked matches (0-12).",
                 -1, &subF, Gdiplus::PointF(x, y + S(30.0f)), &textS);

    // Ownership disclaimer banner
    const float noteY = y + S(58.0f);
    Gdiplus::RectF noteBanner(x, noteY, w, S(38.0f));
    fillRoundRect(g, noteBanner, S(9.0f), Colors::AmberBg);
    strokeRoundRect(g, noteBanner, S(9.0f), Colors::AmberBorder, 1.0f);
    Gdiplus::SolidBrush amberBrush(Colors::AmberText);
    Gdiplus::StringFormat sfCenterY;
    sfCenterY.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    g.DrawString(L"Note: A match is a suggestion only. Ownership must be verified by an authorized person before returning an item.",
                 -1, &lblF, Gdiplus::RectF(x + S(16.0f), noteY, w - S(32.0f), S(38.0f)),
                 &sfCenterY, &amberBrush);

    // Selector card (hosts cbMatchLost_ at y + 118)
    const float selY = noteY + S(50.0f);
    Gdiplus::RectF selCard(x, selY, w, S(68.0f));
    drawCard(g, selCard, S(12.0f));
    g.DrawString(L"SELECT LOST REPORT", -1, &lblF,
                 Gdiplus::PointF(x + S(18.0f), selY + S(10.0f)), &textS);

    IconKind matchIco = IconKind::Matching;
    drawButtonBox(g, Gdiplus::RectF(x + w - S(162.0f), selY + S(24.0f), S(144.0f), S(32.0f)),
                  L"Find Matches", true, !matchComboLostIds_.empty(), &matchIco,
                  [this]() {
                      const int idx = static_cast<int>(SendMessageW(cbMatchLost_, CB_GETCURSEL, 0, 0));
                      if (idx >= 0 && idx < static_cast<int>(matchComboLostIds_.size())) {
                          selectedLostId_ = matchComboLostIds_[static_cast<std::size_t>(idx)];
                          runMatchingForSelected();
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      }
                  });

    float curY = selY + S(84.0f);

    if (matchComboLostIds_.empty()) {
        Gdiplus::RectF emptyCard(x, curY, w, S(160.0f));
        drawCard(g, emptyCard, S(12.0f));
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(L"No Lost reports available to match.", -1, &cardTitleF,
                     Gdiplus::RectF(x, curY + S(44.0f), w, S(28.0f)), &sf, &textS);
        drawButtonBox(g, Gdiplus::RectF(x + w * 0.5f - S(80.0f), curY + S(90.0f), S(160.0f), S(34.0f)),
                      L"Report Lost Item", true, true, nullptr,
                      [this]() { openNewReportDialog(ReportType::Lost); });
        curY += S(180.0f);
    } else {
        const Report* lostRep = sys_.searchById(selectedLostId_);
        if (lostRep) {
            Gdiplus::RectF sumBox(x, curY, w, S(58.0f));
            fillRoundRect(g, sumBox, S(10.0f), Colors::PrimarySoft);
            strokeRoundRect(g, sumBox, S(10.0f), Colors::PrimarySoftBorder, 1.0f);

            float textLeft = x + S(16.0f);
            Gdiplus::Image* lostThumb = getCachedPhoto(lostRep->getPhotoPath());
            if (lostThumb) {
                drawImageFit(g, lostThumb, Gdiplus::RectF(x + S(12.0f), curY + S(9.0f), S(40.0f), S(40.0f)),
                             S(7.0f), Colors::Surface, Colors::PrimarySoftBorder);
                textLeft += S(48.0f);
            }
            std::wstring info = L"Target Lost Report #" + std::to_wstring(lostRep->getId()) +
                                L": " + toWide(lostRep->getItemName()) +
                                L"  |  Category: " + toWide(lostRep->getCategory()) +
                                L"  |  Colour: " + toWide(lostRep->getColour().empty() ? "-" : lostRep->getColour()) +
                                L"  |  Location: " + toWide(lostRep->getLocation().empty() ? "-" : lostRep->getLocation()) +
                                L"  |  Date: " + toWide(lostRep->getDate());
            Gdiplus::SolidBrush pBrush(Colors::FoundText);
            g.DrawString(info.c_str(), -1, &lblF,
                         Gdiplus::RectF(textLeft, curY, x + w - textLeft - S(16.0f), S(58.0f)),
                         &sfCenterY, &pBrush);
            curY += S(72.0f);
        }

        if (!hasRunMatch_ || currentMatches_.empty()) {
            Gdiplus::RectF emptyCard(x, curY, w, S(140.0f));
            drawCard(g, emptyCard, S(12.0f));
            Gdiplus::StringFormat sf;
            sf.SetAlignment(Gdiplus::StringAlignmentCenter);
            g.DrawString(L"No matching Active Found reports were discovered.", -1, &cardTitleF,
                         Gdiplus::RectF(x, curY + S(44.0f), w, S(28.0f)), &sf, &textS);
            g.DrawString(L"Only Active Found reports with score > 0 appear here.", -1, &subF,
                         Gdiplus::RectF(x, curY + S(76.0f), w, S(24.0f)), &sf, &textS);
            curY += S(156.0f);
        } else {
            for (const auto& m : currentMatches_) {
                const Report& fr = m.foundReport;
                const float cardH = S(132.0f);
                Gdiplus::RectF mc(x, curY, w, cardH);
                drawCard(g, mc, S(12.0f));

                float contentLeft = mc.X + S(20.0f);
                Gdiplus::Image* foundThumb = getCachedPhoto(fr.getPhotoPath());
                if (foundThumb) {
                    drawImageFit(g, foundThumb,
                                 Gdiplus::RectF(mc.X + S(18.0f), mc.Y + S(16.0f), S(48.0f), S(48.0f)),
                                 S(8.0f), Colors::SurfaceAlt, Colors::Border);
                    contentLeft += S(60.0f);
                }

                std::wstring hdr = L"#" + std::to_wstring(fr.getId()) + L"  " + toWide(fr.getItemName());
                g.DrawString(hdr.c_str(), -1, &cardTitleF,
                             Gdiplus::PointF(contentLeft, mc.Y + S(16.0f)), &textP);

                std::wstring meta = toWide(fr.getCategory()) + L"  |  Colour: " +
                                    toWide(fr.getColour().empty() ? "-" : fr.getColour()) +
                                    L"  |  Location: " +
                                    toWide(fr.getLocation().empty() ? "-" : fr.getLocation()) +
                                    L"  |  Date: " + toWide(fr.getDate());
                g.DrawString(meta.c_str(), -1, &subF,
                             Gdiplus::PointF(contentLeft, mc.Y + S(42.0f)), &textS);

                // Score badge + bar on top right
                const float barW = S(160.0f);
                const float barX = mc.X + w - barW - S(104.0f);
                const float barY = mc.Y + S(22.0f);
                Gdiplus::RectF track(barX, barY, barW, S(10.0f));
                fillRoundRect(g, track, S(5.0f), Colors::ResolvedBg);
                const float ratio = static_cast<float>(m.score) / 12.0f;
                const Gdiplus::Color barColor = (m.score >= 8) ? Colors::ActiveText
                                              : (m.score >= 5) ? Colors::Primary
                                                               : Colors::AmberText;
                if (ratio > 0.0f) {
                    fillRoundRect(g, Gdiplus::RectF(barX, barY, std::max(S(10.0f), barW * ratio), S(10.0f)),
                                  S(5.0f), barColor);
                }

                std::wstring scoreTxt = std::to_wstring(m.score) + L" / 12";
                drawPill(g, Gdiplus::RectF(mc.X + w - S(90.0f), mc.Y + S(14.0f), S(70.0f), S(26.0f)),
                         scoreTxt, pillF, Colors::PrimarySoft, Colors::Primary, Colors::PrimarySoftBorder);

                // Reason pills returned by backend
                float rx = mc.X + S(20.0f);
                const float ry = mc.Y + S(76.0f);
                for (const auto& reason : m.reasons) {
                    const std::wstring wr = toWide(reason);
                    const float rw = std::min(S(240.0f), S(24.0f) + static_cast<float>(wr.size()) * S(6.4f));
                    if (rx + rw > mc.X + w - S(230.0f)) break;
                    drawPill(g, Gdiplus::RectF(rx, ry, rw, S(26.0f)), wr, pillF,
                             Colors::ActiveBg, Colors::ActiveText, Colors::ActiveBorder);
                    rx += rw + S(8.0f);
                }

                // Action buttons on right bottom
                const int foundId = fr.getId();
                drawButtonBox(g, Gdiplus::RectF(mc.X + w - S(218.0f), mc.Y + S(74.0f), S(90.0f), S(32.0f)),
                              L"Details", false, true, nullptr,
                              [this, foundId]() { openReportDetails(foundId); });
                drawButtonBox(g, Gdiplus::RectF(mc.X + w - S(120.0f), mc.Y + S(74.0f), S(100.0f), S(32.0f)),
                              L"Submit Claim", true, true, nullptr,
                              [this, foundId]() { openSubmitClaim(foundId); });

                curY += cardH + S(14.0f);
            }
        }
    }

    const float totalContentH = (curY + S(20.0f)) - y;
    const float viewportH = static_cast<float>(clientH_) - S(64.0f) - S(24.0f);
    maxScrollY_ = std::max(0, static_cast<int>(totalContentH - viewportH));
}

void MainWindow::drawClaimsPage(Gdiplus::Graphics& g, float x, float y, float w) {
    Gdiplus::Font h1F(L"Segoe UI", 17.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font subF(L"Segoe UI", 9.8f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
    Gdiplus::Font tblHdrF(L"Segoe UI", 8.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font tblF(L"Segoe UI", 9.4f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
    Gdiplus::Font pillF(L"Segoe UI", 8.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::SolidBrush textP(Colors::TextPrimary);
    Gdiplus::SolidBrush textS(Colors::TextSecondary);

    g.DrawString(L"Claims Queue (FIFO)", -1, &h1F, Gdiplus::PointF(x, y), &textP);
    g.DrawString(L"Pending ownership claims are reviewed in strict First-In, First-Out order by an operator.",
                 -1, &subF, Gdiplus::PointF(x, y + S(30.0f)), &textS);

    const std::vector<ClaimRequest> claims = sys_.getPendingClaims();

    IconKind plusIco = IconKind::Plus;
    drawButtonBox(g, Gdiplus::RectF(x + w - S(298.0f), y + S(6.0f), S(132.0f), S(34.0f)),
                  L"Submit Claim", false, true, &plusIco, [this]() { openSubmitClaim(0); });

    IconKind chkIco = IconKind::Check;
    drawButtonBox(g, Gdiplus::RectF(x + w - S(156.0f), y + S(6.0f), S(156.0f), S(34.0f)),
                  L"Review Next Claim", true, !claims.empty(), &chkIco,
                  [this]() { openReviewNextClaim(); });

    const float tblY = y + S(68.0f);
    const float hdrH = S(36.0f);
    const float rowH = S(54.0f);
    const float tblH = claims.empty() ? S(210.0f) : hdrH + static_cast<float>(claims.size()) * rowH + S(12.0f);

    Gdiplus::RectF tblCard(x, tblY, w, tblH);
    drawCard(g, tblCard, S(12.0f));

    if (claims.empty()) {
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(L"The claims queue is empty.", -1, &h1F,
                     Gdiplus::RectF(x, tblY + S(58.0f), w, S(34.0f)), &sf, &textS);
        g.DrawString(L"Submit a claim from Smart Matching or using the Submit Claim button above.",
                     -1, &subF, Gdiplus::RectF(x, tblY + S(98.0f), w, S(24.0f)), &sf, &textS);
        drawButtonBox(g, Gdiplus::RectF(x + w * 0.5f - S(70.0f), tblY + S(136.0f), S(140.0f), S(34.0f)),
                      L"Submit Claim", true, true, &plusIco, [this]() { openSubmitClaim(0); });
    } else {
        Gdiplus::SolidBrush hdrBg(Colors::SurfaceAlt);
        g.FillRectangle(&hdrBg, tblCard.X + 1.0f, tblY + 1.0f, w - 2.0f, hdrH);
        Gdiplus::Pen sepPen(Colors::Border, 1.0f);
        g.DrawLine(&sepPen, tblCard.X, tblY + hdrH, tblCard.X + w, tblY + hdrH);

        const float cPos = tblCard.X + S(18.0f);
        const float cRep = tblCard.X + S(100.0f);
        const float cName = tblCard.X + S(270.0f);
        const float cDet = tblCard.X + S(440.0f);
        const float cStat = tblCard.X + w - S(140.0f);

        g.DrawString(L"QUEUE #", -1, &tblHdrF, Gdiplus::PointF(cPos, tblY + S(10.0f)), &textS);
        g.DrawString(L"REPORT", -1, &tblHdrF, Gdiplus::PointF(cRep, tblY + S(10.0f)), &textS);
        g.DrawString(L"CLAIMANT", -1, &tblHdrF, Gdiplus::PointF(cName, tblY + S(10.0f)), &textS);
        g.DrawString(L"CLAIM DETAILS", -1, &tblHdrF, Gdiplus::PointF(cDet, tblY + S(10.0f)), &textS);
        g.DrawString(L"STATUS", -1, &tblHdrF, Gdiplus::PointF(cStat, tblY + S(10.0f)), &textS);

        Gdiplus::StringFormat sf;
        sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);

        float ry = tblY + hdrH;
        for (std::size_t i = 0; i < claims.size(); ++i) {
            const auto& c = claims[i];
            const Report* r = sys_.searchById(c.reportId);
            std::wstring repLabel = L"#" + std::to_wstring(c.reportId);
            if (r) repLabel += L" " + toWide(r->getItemName());

            g.DrawString((L"#" + std::to_wstring(i + 1)).c_str(), -1, &tblHdrF,
                         Gdiplus::RectF(cPos, ry, S(60.0f), rowH), &sf,
                         i == 0 ? &textP : &textS);
            g.DrawString(repLabel.c_str(), -1, &tblF,
                         Gdiplus::RectF(cRep, ry, cName - cRep - S(10.0f), rowH), &sf, &textP);
            g.DrawString(toWide(c.claimantName).c_str(), -1, &tblF,
                         Gdiplus::RectF(cName, ry, cDet - cName - S(10.0f), rowH), &sf, &textP);
            g.DrawString(toWide(c.claimDetails).c_str(), -1, &tblF,
                         Gdiplus::RectF(cDet, ry, cStat - cDet - S(12.0f), rowH), &sf, &textS);

            drawPill(g, Gdiplus::RectF(cStat, ry + S(15.0f), S(116.0f), S(24.0f)),
                     i == 0 ? L"Next in Queue" : L"Waiting", pillF,
                     i == 0 ? Colors::AmberBg : Colors::ResolvedBg,
                     i == 0 ? Colors::AmberText : Colors::ResolvedText,
                     i == 0 ? Colors::AmberBorder : Colors::ResolvedBorder);

            g.DrawLine(&sepPen, tblCard.X + S(12.0f), ry + rowH,
                       tblCard.X + w - S(12.0f), ry + rowH);
            ry += rowH;
        }
    }

    const float totalContentH = (tblY + tblH + S(28.0f)) - y;
    const float viewportH = static_cast<float>(clientH_) - S(64.0f) - S(24.0f);
    maxScrollY_ = std::max(0, static_cast<int>(totalContentH - viewportH));
}

void MainWindow::drawAboutPage(Gdiplus::Graphics& g, float x, float y, float w) {
    Gdiplus::Font h1F(L"Segoe UI", 17.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font cardTitleF(L"Segoe UI", 12.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font lblF(L"Segoe UI", 9.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::Font valF(L"Segoe UI", 9.8f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
    Gdiplus::SolidBrush textP(Colors::TextPrimary);
    Gdiplus::SolidBrush textS(Colors::TextSecondary);

    g.DrawString(L"About CampusFind", -1, &h1F, Gdiplus::PointF(x, y), &textP);

    Gdiplus::RectF card(x, y + S(46.0f), w, S(390.0f));
    drawCard(g, card, S(12.0f));

    g.DrawString(L"Campus Lost & Found Management System", -1, &cardTitleF,
                 Gdiplus::PointF(card.X + S(24.0f), card.Y + S(22.0f)), &textP);

    struct InfoRow { const wchar_t* k; std::wstring v; };
    const InfoRow rows[] = {
        {L"Project Team", L"DSA Group 05 (Data Structures & Algorithms)"},
        {L"Implementation", L"C++17 OOP Backend + Native Windows Desktop UI (Win32 + GDI+)"},
        {L"Primary Storage", L"Manually implemented Singly Linked List (" +
                             std::to_wstring(sys_.getLinkedListSize()) + L" reports loaded)"},
        {L"Fast Lookup Index", L"Manually implemented Hash Table with Separate Chaining (" +
                               std::to_wstring(sys_.getHashTableSize()) + L" indexed entries)"},
        {L"Claims Workflow", L"Manually implemented FIFO Queue (manual operator verification required)"},
        {L"Undo / Redo", L"Dual manually implemented History Stacks (Add, Update, Delete)"},
        {L"Matching Algorithm", L"Weighted Scoring (0-12): Category (+3), Colour (+2/+1), Location (+2), Date (+2/+1), Keywords (+3)"},
        {L"Local Data File", toWide(sys_.getDataFilePath())}
    };

    float ry = card.Y + S(62.0f);
    for (const auto& row : rows) {
        Gdiplus::RectF rr(card.X + S(24.0f), ry, w - S(48.0f), S(34.0f));
        fillRoundRect(g, rr, S(7.0f), Colors::SurfaceAlt);
        g.DrawString(row.k, -1, &lblF, Gdiplus::PointF(rr.X + S(12.0f), rr.Y + S(8.0f)), &textS);
        g.DrawString(row.v.c_str(), -1, &valF, Gdiplus::PointF(rr.X + S(180.0f), rr.Y + S(8.0f)), &textP);
        ry += S(38.0f);
    }

    maxScrollY_ = 0;
}

void MainWindow::drawToast(Gdiplus::Graphics& g, float clientW, float clientH) {
    if (!toastVisible_ || toastText_.empty()) return;

    const float tw = std::min(S(420.0f), S(90.0f) + static_cast<float>(toastText_.size()) * S(6.5f));
    const float th = S(40.0f);
    Gdiplus::RectF tr(clientW - tw - S(24.0f), clientH - th - S(22.0f), tw, th);

    fillRoundRect(g, tr, S(10.0f), toastIsError_ ? Colors::DangerBg : Colors::TextPrimary);
    strokeRoundRect(g, tr, S(10.0f), toastIsError_ ? Colors::DangerBorder : Colors::TextPrimary, 1.0f);

    Gdiplus::Font tf(L"Segoe UI", 9.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
    Gdiplus::SolidBrush fg(toastIsError_ ? Colors::DangerText : Colors::Surface);
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    g.DrawString(toastText_.c_str(), -1, &tf, tr, &sf, &fg);
}

}  // namespace CampusLostFound::UI
