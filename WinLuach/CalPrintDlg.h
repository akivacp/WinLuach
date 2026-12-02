// =============================================================================
// WinLuach - Hebrew Calendar Application
// File:    CalPrintDlg.h
// Purpose: Calendar printing and print-preview.
//          Provides:
//            - CalPrintOptions  (range, orientation, margins)
//            - DrawCalMonthPage (renders one month to any DC)
//            - BuildPageList    (enumerates pages from options)
//            - DoPrint          (shows CPrintDialog and prints)
//            - CCalPrintDlg     (print options dialog)
//            - CCalPreviewDlg   (full print-preview window)
// =============================================================================

#pragma once
#include "pch.h"
#include "HebrewDate.h"
#include "HolidayEngine.h"
#include "Settings.h"
#include <cstdint>
#include <functional>
#include <optional>

class CMainFrame;

// ── Simple page options (orientation + margins, no range) ─────────────────────

enum class PrintScale { Fit, Reduce, Zoom, Tile, Booklet, None };

enum class PageChoice { All, CurrentPage, CurrentView, Pages, Selected };

struct PrintPaper
{
    std::vector<BYTE> deviceMode, deviceNames;
    float shortEdge = 8.5f, longEdge = 11.0f;
    bool numberPages = false;
    PrintScale scaling = PrintScale::Fit;
    int zoomPercent = 100;
    bool autoRotate = false, autoCenter = true;
    PageChoice pageChoice = PageChoice::All;
    int currentSide = 0;
    CString pageText;
    std::vector<int> selectedSides;
};

class PrintThumbnailList : public CListBox
{
public:
    std::function<int(CDC&, CRect, int)> render;
    void DrawItem(LPDRAWITEMSTRUCT item) override;
};

class LivePrintPreview : public CStatic
{
public:
    void Initialize(CWnd* owner, CFont* font, CRect area,
        std::function<int(CDC&, CRect, int)> renderer);
    void ReadScale(PrintPaper& opts);
    void Refresh(UINT command);
    bool Validate(const PrintPaper& opts);
private:
    void DrawItem(LPDRAWITEMSTRUCT item) override;
    CComboBox mode, range;
    CButton rotate, center, toggleThumbs;
    CEdit pageText;
    CStatic rangeHint;
    PrintThumbnailList thumbs;
    int sideCount = 0;
    bool showingThumbs = false;
    void SyncThumbnails(int count);
    CStatic zoomLabel, pageLabel;
    CEdit zoom;
    CButton prev, next;
    int index = 0;
    std::function<int(CDC&, CRect, int)> draw;
};

class PrintDestinationControls
{
public:
    void Create(CWnd* owner, CFont* font, int width, PrintPaper& paper);
    void Refresh(PrintPaper& paper);
    void OnPrinter(PrintPaper& paper);
    void OnPaper(PrintPaper& paper);

private:
    CButton documentForm;
    int manualForm = CB_ERR;
public:
    void ApplyDocumentForm(PrintPaper& paper, bool remember);
private:
    CStatic printerLabel, paperLabel;
    CComboBox printers, papers;
    std::vector<POINT> sizes;
    std::vector<WORD> ids;
};

struct SimplePageOpts : PrintPaper
{
    bool  landscape = false;
    float mTop  = 0.0f;
    float mBot  = 0.0f;
    float mLeft = 0.0f;
    float mRight= 0.0f;
    bool  use24hr = false;
    bool  includePersonalCalendars = true;
    bool  wrapCalendarEntries = false;
};

// ── Print options ─────────────────────────────────────────────────────────────

struct CalPrintOptions : PrintPaper
{
    enum Range { RANGE_MONTH = 0, RANGE_YEAR = 1, RANGE_12 = 2, RANGE_WEEK = 3 };

    Range range         = RANGE_MONTH;
    bool  landscape     = true;
    float mTop          = 0.50f;
    float mBot          = 0.50f;
    float mLeft         = 0.50f;
    float mRight        = 0.50f;
    bool     includeZmanim  = false;
    int      calendarShare  = 56;  // Percent of the shared space above the footer
    uint32_t zmanimColumns  = 0x7FFF;  // bitmask: which of 15 columns to include
    bool     showFooter     = true;
    bool     includePersonalCalendars = true;
    bool     wrapCalendarEntries = false;
    bool     use24hr        = false;
    bool     twoColumns     = false;
    bool     hebrewPrint    = false;   // true → print Hebrew calendar months
    bool     rtlPrint            = false;   // true → right-to-left layout (Hebrew mode)
    bool     useHebrewNumerals   = false;   // true → א,ב,ג… instead of 1,2,3…
};

// Render function type for single-page prints: DC, page rect, showFooter.
using PageRenderFn = std::function<void(CDC*, const CRect&, bool)>;

// ── Free functions ────────────────────────────────────────────────────────────

// Renders one calendar month nicely to any DC, filling rcPage.
// When opts.includeZmanim is true, a weekly zmanim table is drawn below the grid.
void DrawCalMonthPage(CDC* pDC, const CRect& rcPage,
                      int year, int month, CMainFrame* pFrame,
                      const CalPrintOptions& opts = CalPrintOptions{});

// Returns the ordered list of (year, month) pages for the given options.
std::vector<std::pair<int, int>> BuildPageList(
    const CalPrintOptions& opts, int viewYear, int viewMonth);

// Shows CPrintDialog and prints all pages. Returns false if cancelled.
bool DoPrint(const CalPrintOptions& opts, CMainFrame* pFrame);

// Low-level single-page print: shows CPrintDialog and invokes render. Returns false if cancelled.
bool SimplePrint(const wchar_t* docName, const SimplePageOpts& opts,
                 PageRenderFn render, bool showFooter = true);

// Renders a daily zmanim table for one month. colMask picks columns; use24hr controls time format.
void DrawZmanimMonthPage(CDC* pDC, const CRect& rcPage,
                         int year, int month, CMainFrame* pFrame,
                         uint32_t colMask = 0x7FFF, bool use24hr = true,
                         bool showFooter = true, bool showSedra = false,
                         uint32_t sedraHolMask = 0);

// Renders one day's details (holidays, learning, zmanim) to any DC.
void DrawDayPage(CDC* pDC, const CRect& rcPage,
                 const GregorianDate& g, CMainFrame* pFrame,
                 bool showFooter = true,
                 uint64_t zmanimMask = UINT64_MAX,
                 bool includePersonalCalendars = true,
                 bool wrapCalendarEntries = false);

// Shows CPrintDialog and prints a zmanim-month page. Returns false if cancelled.
bool DoPrintZmanimMonth(int year, int month, CMainFrame* pFrame,
                        uint32_t colMask = 0x7FFF);

// Shows CPrintDialog and prints a single day detail page.
bool DoPrintDay(const GregorianDate& g, CMainFrame* pFrame);

// Shows CPrintDialog and prints day details for each selected day.
bool DoPrintDays(const std::vector<GregorianDate>& dates, CMainFrame* pFrame);

// Renders a list of events for a year to any DC (portrait, multi-page aware via pageIndex/totalPages).
// categoryMask bits: 0=Birthday,1=Anniversary,2=Yahrzeit,3=Custom; separateCategories groups by type.
void DrawEventsListPage(CDC* pDC, const CRect& rcPage,
                        const std::vector<UserEventEntry>& events,
                        int gregYear, int pageIndex, int totalPages,
                        bool showFooter = true,
                        uint8_t categoryMask = 0x0F,
                        bool separateCategories = false);

// Shows a year-picker + page setup dialog and prints all event list pages.
bool DoPrintEventsList(CMainFrame* pFrame);

// ── Print options dialog ──────────────────────────────────────────────────────

class CCalPrintDlg : public CDialog
{
public:
    explicit CCalPrintDlg(CMainFrame* pFrame, CWnd* pParent = nullptr,
                          std::optional<CalPrintOptions::Range> initialRange = std::nullopt);
    virtual INT_PTR DoModal() override;

    CalPrintOptions GetOptions() const { return m_opts; }

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnBnPreview();
    afx_msg void OnPageSetup();
    LivePrintPreview m_live;
    BOOL OnCommand(WPARAM wParam, LPARAM lParam) override;
    afx_msg void OnPrinter();
    afx_msg void OnPaper();
    afx_msg void OnTab();
    CListBox m_tabs;
    std::vector<HWND> m_sections[3];
    PrintDestinationControls m_destination;
    CButton m_setup, m_numbers;

    DECLARE_MESSAGE_MAP()

private:
    CMainFrame*     m_pFrame;
    CalPrintOptions m_opts;
    std::optional<CalPrintOptions::Range> m_initialRange;

    CButton m_radWeek, m_radMonth, m_radYear, m_rad12;
    CButton m_radPortrait, m_radLandscape;
    CEdit   m_editTop, m_editBot, m_editLeft, m_editRight;
    CButton m_chkZmanim;
    CComboBox m_comboCalendarShare;
    CButton m_btnPreview;
    CButton m_chkCol[15];
    CButton m_chkShowFooter;
    CButton m_chkPersonalCalendars;
    CComboBox m_comboCalendarEntryText;
    CButton m_chk24hr;
    CButton m_chkTwoColumns;
    CButton m_radCivil, m_radHebrew;
    CButton m_chkRtl;
    CButton m_chkHebrewNumerals;

    enum {
        IDC_PD_RAD_MONTH   = 200,
        IDC_PD_RAD_YEAR    = 201,
        IDC_PD_RAD_12      = 202,
        IDC_PD_RAD_PORT    = 203,
        IDC_PD_RAD_LAND    = 204,
        IDC_PD_EDT_TOP     = 205,
        IDC_PD_EDT_BOT     = 206,
        IDC_PD_EDT_LEFT    = 207,
        IDC_PD_EDT_RIGHT   = 208,
        IDC_PD_BTN_PREVIEW = 210,
        IDC_PD_CHK_ZMANIM  = 211,
        IDC_PD_COL_0       = 212,   // first of 15 column checkboxes (212..226)
        IDC_PD_CHK_FOOTER  = 227,
        IDC_PD_CHK_24HR    = 228,
        IDC_PD_CHK_2COL    = 229,
        IDC_PD_RAD_CIVIL   = 230,
        IDC_PD_RAD_HEBREW  = 231,
        IDC_PD_CHK_RTL     = 232,
        IDC_PD_CHK_HEB_NUM = 233,
        IDC_PD_RAD_WEEK   = 234,
        IDC_PD_CHK_PERSONAL = 235,
        IDC_PD_CALENDAR_SHARE = 236,
        IDC_PD_ENTRY_TEXT = 237,
    };

    void ReadControls();
};

// ── Page setup + preview dialog (for day details and zmanim-month prints) ─────

class CSimplePageSetupDlg : public CDialog
{
public:
    CSimplePageSetupDlg(PageRenderFn render,
                        const wchar_t* docName, bool defaultLandscape,
                        CWnd* pParent = nullptr);
    virtual INT_PTR DoModal() override;

    // Optional: pass a shared_ptr<bool> to add a 12/24-hr checkbox to the dialog.
    // ReadControls() will update *ptr before each render/print call.
    void SetUse24HrPtr(std::shared_ptr<bool> p) { m_pUse24hr = std::move(p); }

protected:
    BOOL OnInitDialog() override;
    afx_msg void OnPreview();
    afx_msg void OnPrint();
    void OnCancel() override;

    DECLARE_MESSAGE_MAP()

private:
    PageRenderFn   m_render;
    std::wstring   m_docName;
    SimplePageOpts m_opts;

    CButton m_radPortrait, m_radLandscape;
    CEdit   m_editTop, m_editBot, m_editLeft, m_editRight;
    CButton m_btnPreview;
    CButton m_chkFooter;
    CButton m_chk24hr;
    std::shared_ptr<bool> m_pUse24hr;

    enum {
        IDC_SPS_RAD_PORT    = 240,
        IDC_SPS_RAD_LAND    = 241,
        IDC_SPS_EDT_TOP     = 242,
        IDC_SPS_EDT_BOT     = 243,
        IDC_SPS_EDT_LEFT    = 244,
        IDC_SPS_EDT_RIGHT   = 245,
        IDC_SPS_BTN_PREVIEW = 246,
        IDC_SPS_CHK_FOOTER  = 247,
        IDC_SPS_CHK_24HR    = 248,
    };

    void ReadControls();
};

// ── Single-page preview dialog (used for day and zmanim-month prints) ─────────

class CSimplePreviewDlg : public CDialog
{
public:
    // render receives (DC, pageRect, showFooter)
    CSimplePreviewDlg(PageRenderFn render,
                      const wchar_t* docName, const SimplePageOpts& opts,
                      bool showFooter = true, CWnd* pParent = nullptr);
    virtual INT_PTR DoModal() override;

protected:
    BOOL OnInitDialog() override;
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnPrint();
    afx_msg void OnSize(UINT nType, int cx, int cy);

    DECLARE_MESSAGE_MAP()

private:
    PageRenderFn m_render;
    std::wstring m_docName;
    SimplePageOpts m_pageOpts;
    bool         m_showFooter;
    CButton      m_btnPrint, m_btnClose;
    enum { IDC_SP_PRINT = 230 };
};

// ── Print-preview dialog ──────────────────────────────────────────────────────

class CCalPreviewDlg : public CDialog
{
public:
    CCalPreviewDlg(const CalPrintOptions& opts, CMainFrame* pFrame,
                   CWnd* pParent = nullptr);
    virtual INT_PTR DoModal() override;

protected:
    BOOL OnInitDialog() override;
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnPrevPage();
    afx_msg void OnNextPage();
    afx_msg void OnPrint();
    afx_msg void OnSize(UINT nType, int cx, int cy);

    DECLARE_MESSAGE_MAP()

private:
    CalPrintOptions                  m_opts;
    CMainFrame*                      m_pFrame;
    std::vector<std::pair<int, int>> m_pages;
    int                              m_curPage = 0;

    CButton m_btnPrev, m_btnNext, m_btnPrint, m_btnClose;
    CComboBox m_pagePicker;
    afx_msg void OnPickPage();

    enum {
        IDC_PRV_PREV  = 220,
        IDC_PRV_NEXT  = 221,
        IDC_PRV_PRINT = 222,
        IDC_PRV_LBL   = 223,
    };

    void UpdateNavButtons();
    void UpdatePageLabel();
    void LayoutButtons();
};
