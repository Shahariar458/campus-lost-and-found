#pragma once

#include "../backend/LostFoundSystem.h"
#include "Theme.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace CampusLostFound::UI
 {

enum class NavPage {
    Overview,
    AllReports,
    LostItems,
    FoundItems,
    SmartMatching,
    ClaimsQueue,
    About
};

enum class SortOrder {
    NewestId,
    OldestId,
    ItemName,
    DateDesc
};

class MainWindow {
public:
    explicit MainWindow(LostFoundSystem& system);
    ~MainWindow();

    bool create(HINSTANCE hInstance, int nCmdShow);
    int runMessageLoop();

private:
    struct HitBox {
        Gdiplus::RectF rect;
        std::function<void()> onClick;
        std::wstring tooltip;
    };

    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void onCreate();
    void onSize(int width, int height);
    void onPaint();
    void onMouseMove(int x, int y);
    void onLButtonDown(int x, int y);
    void onMouseWheel(short delta);
    void onCommand(WPARAM wParam, LPARAM lParam);

    void layoutChildControls();
    void refreshMatchingCombo();
    void runMatchingForSelected();
    void switchPage(NavPage page);
    void showToast(const std::string& message, bool isError = false);

    // Drawing helpers
    void drawSidebar(Gdiplus::Graphics& g, float w, float h);
    void drawTopBar(Gdiplus::Graphics& g, float x, float w, float h);
    void drawContent(Gdiplus::Graphics& g, float x, float y, float w, float h);

    void drawOverviewPage(Gdiplus::Graphics& g, float x, float y, float w);
    void drawReportsPage(Gdiplus::Graphics& g, float x, float y, float w);
    void drawMatchingPage(Gdiplus::Graphics& g, float x, float y, float w);
    void drawClaimsPage(Gdiplus::Graphics& g, float x, float y, float w);
    void drawAboutPage(Gdiplus::Graphics& g, float x, float y, float w);
    void drawToast(Gdiplus::Graphics& g, float clientW, float clientH);

    void drawButtonBox(Gdiplus::Graphics& g,
                       const Gdiplus::RectF& rect,
                       const std::wstring& label,
                       bool primary,
                       bool enabled,
                       IconKind* icon,
                       std::function<void()> onClick);

    void openNewReportDialog(ReportType defaultType);
    void openReportDetails(int reportId);
    void openEditReport(int reportId);
    void deleteReportWithConfirm(int reportId);
    void openSubmitClaim(int preselectedId);
    void openReviewNextClaim();

    std::vector<Report> getFilteredSortedReports(int fixedTypeFilter) const;
    Gdiplus::Image* getCachedPhoto(const std::string& storedPath);
    float S(float px) const { return scaleF(px, dpi_); }
    int Si(int px) const { return scalePx(px, dpi_); }

    LostFoundSystem& sys_;
    HWND hwnd_ = nullptr;
    HWND edGlobalSearch_ = nullptr;
    HWND cbMatchLost_ = nullptr;
    HFONT uiFont_ = nullptr;
    HBRUSH searchBgBrush_ = nullptr;
    UINT dpi_ = 96;

    int clientW_ = 1280;
    int clientH_ = 780;
    NavPage currentPage_ = NavPage::Overview;
    int scrollY_ = 0;
    int maxScrollY_ = 0;

    // Filters
    std::string searchQuery_;
    int typeFilter_ = -1;    // -1 All, 0 Lost, 1 Found
    int statusFilter_ = -1;  // -1 All, 0 Active, 1 Resolved
    SortOrder sortOrder_ = SortOrder::NewestId;

    // Matching state
    int selectedLostId_ = 0;
    std::vector<int> matchComboLostIds_;
    std::vector<MatchResult> currentMatches_;
    bool hasRunMatch_ = false;

    // Interaction & toast
    std::vector<HitBox> hitBoxes_;
    std::unordered_map<std::string, std::unique_ptr<Gdiplus::Image>> photoCache_;
    int hoveredIndex_ = -1;
    std::wstring toastText_;
    bool toastIsError_ = false;
    bool toastVisible_ = false;
};

}  // namespace CampusLostFound::UI
