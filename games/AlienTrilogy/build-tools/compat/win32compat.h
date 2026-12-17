// win32compat.h: the part of the Windows API that Alien Trilogy's PC host uses, for Linux (the MiSTer hybrid
// build). GDI drawing works on memory bitmaps (win32gdi.cpp); the window is one screen buffer that the MiSTer
// layer presents. MiSTer port, WindyCityJess 2026-12-12. MIT, as the game it builds.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cwchar>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <strings.h>
#include <unistd.h>

#define WINAPI
#define CALLBACK
#define APIENTRY
#define __stdcall
#define __cdecl
#define __declspec(x)
#define FAR
#define NEAR
#define CONST const
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
#define MAX_PATH 260

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef uint32_t DWORD;
typedef long LONG;   // as wide as Windows code expects in max(1L, rect.right)
typedef unsigned long ULONG;
typedef int64_t LONGLONG;
typedef uint64_t ULONGLONG;
typedef uint64_t DWORD64;
typedef unsigned int UINT;
typedef int INT;
typedef size_t SIZE_T;
typedef intptr_t INT_PTR;
typedef uintptr_t UINT_PTR;
typedef intptr_t LONG_PTR;
typedef uintptr_t ULONG_PTR;
typedef ULONG_PTR DWORD_PTR;
typedef intptr_t LPARAM;
typedef uintptr_t WPARAM;
typedef intptr_t LRESULT;
typedef long HRESULT;
typedef char CHAR;
typedef wchar_t WCHAR;
typedef float FLOAT;
typedef void VOID;
typedef void* LPVOID;
typedef const void* LPCVOID;
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef wchar_t* LPWSTR;
typedef const wchar_t* LPCWSTR;
typedef DWORD* LPDWORD;
typedef BYTE* LPBYTE;
typedef DWORD COLORREF;
typedef WORD ATOM;
typedef void* HANDLE;
typedef HANDLE HMODULE;
typedef HANDLE HINSTANCE;
typedef HANDLE HICON;
typedef HANDLE HCURSOR;
typedef HANDLE HMENU;
typedef HANDLE HMONITOR;
typedef HANDLE HGLOBAL;
typedef HANDLE HLOCAL;
typedef HANDLE HRAWINPUT;
typedef void* FARPROC;
typedef LONG NTSTATUS;

struct GdiObject;
struct GdiDC;
struct GdiWindow;
typedef GdiDC* HDC;
typedef GdiWindow* HWND;
typedef GdiObject* HGDIOBJ;
typedef GdiObject* HBITMAP;
typedef GdiObject* HBRUSH;
typedef GdiObject* HPEN;
typedef GdiObject* HFONT;
typedef GdiObject* HRGN;
typedef GdiObject* HPALETTE;

#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define S_OK ((HRESULT)0)
#define S_FALSE ((HRESULT)1)
#define E_FAIL ((HRESULT)0x80004005L)
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#define FAILED(hr) (((HRESULT)(hr)) < 0)

typedef struct tagRECT { LONG left, top, right, bottom; } RECT, *LPRECT;
typedef const RECT* LPCRECT;
typedef struct tagPOINT { LONG x, y; } POINT, *LPPOINT;
typedef struct tagSIZE { LONG cx, cy; } SIZE, *LPSIZE;
typedef union _LARGE_INTEGER { struct { DWORD LowPart; LONG HighPart; }; LONGLONG QuadPart; } LARGE_INTEGER;
typedef union _ULARGE_INTEGER { struct { DWORD LowPart; DWORD HighPart; }; ULONGLONG QuadPart; } ULARGE_INTEGER;
typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef struct _SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
typedef struct _GUID { uint32_t Data1; uint16_t Data2, Data3; uint8_t Data4[8]; } GUID;

#define RGB(r,g,b) ((COLORREF)(((BYTE)(r)) | ((WORD)((BYTE)(g)) << 8) | (((DWORD)(BYTE)(b)) << 16)))
#define GetRValue(c) ((BYTE)(c))
#define GetGValue(c) ((BYTE)(((WORD)(c)) >> 8))
#define GetBValue(c) ((BYTE)((c) >> 16))
#define LOWORD(l) ((WORD)(((DWORD_PTR)(l)) & 0xffff))
#define HIWORD(l) ((WORD)((((DWORD_PTR)(l)) >> 16) & 0xffff))
#define LOBYTE(w) ((BYTE)(((DWORD_PTR)(w)) & 0xff))
#define MAKELONG(a,b) ((LONG)(((WORD)(((DWORD_PTR)(a)) & 0xffff)) | ((DWORD)((WORD)(((DWORD_PTR)(b)) & 0xffff))) << 16))
#define MAKELPARAM(l,h) ((LPARAM)(DWORD)MAKELONG(l,h))
#define MAKEINTRESOURCEW(i) ((LPWSTR)((ULONG_PTR)((WORD)(i))))
#define GET_X_LPARAM(lp) ((int)(short)LOWORD(lp))
#define GET_Y_LPARAM(lp) ((int)(short)HIWORD(lp))
#define GET_WHEEL_DELTA_WPARAM(w) ((short)HIWORD(w))
#define GET_XBUTTON_WPARAM(w) (HIWORD(w))
#define WHEEL_DELTA 120
#define XBUTTON1 1
#define XBUTTON2 2

// ---- GDI ----
typedef struct tagBITMAPINFOHEADER { DWORD biSize; int32_t biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage; int32_t biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant; } BITMAPINFOHEADER;
typedef struct tagRGBQUAD { BYTE rgbBlue, rgbGreen, rgbRed, rgbReserved; } RGBQUAD;
typedef struct tagBITMAPINFO { BITMAPINFOHEADER bmiHeader; RGBQUAD bmiColors[1]; } BITMAPINFO;
#pragma pack(push,2)
typedef struct tagBITMAPFILEHEADER { WORD bfType; DWORD bfSize; WORD bfReserved1, bfReserved2; DWORD bfOffBits; } BITMAPFILEHEADER;
#pragma pack(pop)
typedef struct tagBITMAP { LONG bmType, bmWidth, bmHeight, bmWidthBytes; WORD bmPlanes, bmBitsPixel; LPVOID bmBits; } BITMAP;
typedef struct _BLENDFUNCTION { BYTE BlendOp, BlendFlags, SourceConstantAlpha, AlphaFormat; } BLENDFUNCTION;
typedef struct tagPAINTSTRUCT { HDC hdc; BOOL fErase; RECT rcPaint; BOOL fRestore, fIncUpdate; BYTE rgbReserved[32]; } PAINTSTRUCT;
typedef struct tagLOGBRUSH { UINT lbStyle; COLORREF lbColor; ULONG_PTR lbHatch; } LOGBRUSH;
typedef struct tagTEXTMETRICW { LONG tmHeight, tmAscent, tmDescent, tmInternalLeading, tmExternalLeading, tmAveCharWidth, tmMaxCharWidth, tmWeight, tmOverhang, tmDigitizedAspectX, tmDigitizedAspectY; WCHAR tmFirstChar, tmLastChar, tmDefaultChar, tmBreakChar; BYTE tmItalic, tmUnderlined, tmStruckOut, tmPitchAndFamily, tmCharSet; } TEXTMETRICW;
#define BI_RGB 0
#define BI_BITFIELDS 3
#define DIB_RGB_COLORS 0
#define SRCCOPY 0x00CC0020
#define SRCPAINT 0x00EE0086
#define SRCAND 0x008800C6
#define SRCINVERT 0x00660046
#define BLACKNESS 0x00000042
#define WHITENESS 0x00FF0062
#define PATCOPY 0x00F00021
#define CAPTUREBLT 0x40000000
#define AC_SRC_OVER 0
#define AC_SRC_ALPHA 1
#define COLORONCOLOR 3
#define HALFTONE 4
#define BLACKONWHITE 1
#define TRANSPARENT 1
#define OPAQUE 2
#define BLACK_BRUSH 4
#define WHITE_BRUSH 0
#define GRAY_BRUSH 2
#define NULL_BRUSH 5
#define HOLLOW_BRUSH NULL_BRUSH
#define WHITE_PEN 6
#define BLACK_PEN 7
#define NULL_PEN 8
#define DC_BRUSH 18
#define DC_PEN 19
#define DEFAULT_GUI_FONT 17
#define PS_SOLID 0
#define PS_DASH 1
#define PS_DOT 2
#define PS_NULL 5
#define PS_INSIDEFRAME 6
#define PS_GEOMETRIC 0x00010000
#define PS_ENDCAP_FLAT 0x00000200
#define PS_ENDCAP_ROUND 0
#define PS_ENDCAP_SQUARE 0x00000100
#define PS_JOIN_MITER 0x00002000
#define PS_JOIN_ROUND 0
#define BS_SOLID 0
#define ALTERNATE 1
#define WINDING 2
#define FW_DONTCARE 0
#define FW_NORMAL 400
#define FW_MEDIUM 500
#define FW_SEMIBOLD 600
#define FW_BOLD 700
#define FW_HEAVY 900
#define FW_BLACK 900
#define DEFAULT_CHARSET 1
#define ANSI_CHARSET 0
#define SHIFTJIS_CHARSET 128
#define RUSSIAN_CHARSET 204
#define OUT_DEFAULT_PRECIS 0
#define OUT_TT_PRECIS 4
#define CLIP_DEFAULT_PRECIS 0
#define DEFAULT_QUALITY 0
#define NONANTIALIASED_QUALITY 3
#define ANTIALIASED_QUALITY 4
#define CLEARTYPE_QUALITY 5
#define DEFAULT_PITCH 0
#define FIXED_PITCH 1
#define VARIABLE_PITCH 2
#define FF_DONTCARE 0
#define FF_SWISS 0x20
#define FF_MODERN 0x30
#define DT_TOP 0
#define DT_LEFT 0
#define DT_CENTER 1
#define DT_RIGHT 2
#define DT_VCENTER 4
#define DT_BOTTOM 8
#define DT_WORDBREAK 0x10
#define DT_SINGLELINE 0x20
#define DT_NOCLIP 0x100
#define DT_CALCRECT 0x400
#define DT_NOPREFIX 0x800
#define DT_END_ELLIPSIS 0x8000
#define TA_LEFT 0
#define TA_RIGHT 2
#define TA_CENTER 6
#define TA_TOP 0
#define TA_BASELINE 24
#define TA_BOTTOM 8
#define CLR_INVALID 0xFFFFFFFF
#define GDI_ERROR 0xFFFFFFFFL
#define HGDI_ERROR ((HGDIOBJ)(intptr_t)-1)
#define OBJ_BITMAP 7
#define ERROR 0
#define NULLREGION 1
#define SIMPLEREGION 2

HDC GetDC(HWND);
int ReleaseDC(HWND, HDC);
HDC CreateCompatibleDC(HDC);
BOOL DeleteDC(HDC);
HBITMAP CreateCompatibleBitmap(HDC, int, int);
HBITMAP CreateDIBSection(HDC, const BITMAPINFO*, UINT, void**, HANDLE, DWORD);
HBITMAP CreateBitmap(int, int, UINT, UINT, const void*);
HGDIOBJ SelectObject(HDC, HGDIOBJ);
BOOL DeleteObject(HGDIOBJ);
HGDIOBJ GetStockObject(int);
HBRUSH CreateSolidBrush(COLORREF);
HBRUSH CreateBrushIndirect(const LOGBRUSH*);
HPEN CreatePen(int, int, COLORREF);
HPEN ExtCreatePen(DWORD, DWORD, const LOGBRUSH*, DWORD, const DWORD*);
HFONT CreateFontW(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR);
int FillRect(HDC, const RECT*, HBRUSH);
int FrameRect(HDC, const RECT*, HBRUSH);
BOOL Rectangle(HDC, int, int, int, int);
BOOL RoundRect(HDC, int, int, int, int, int, int);
BOOL Ellipse(HDC, int, int, int, int);
BOOL Polygon(HDC, const POINT*, int);
BOOL Polyline(HDC, const POINT*, int);
BOOL MoveToEx(HDC, int, int, LPPOINT);
BOOL LineTo(HDC, int, int);
COLORREF SetPixel(HDC, int, int, COLORREF);
COLORREF GetPixel(HDC, int, int);
BOOL SetPixelV(HDC, int, int, COLORREF);
BOOL BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD);
BOOL StretchBlt(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
int StretchDIBits(HDC, int, int, int, int, int, int, int, int, const void*, const BITMAPINFO*, UINT, DWORD);
int SetDIBitsToDevice(HDC, int, int, DWORD, DWORD, int, int, UINT, UINT, const void*, const BITMAPINFO*, UINT);
int GetDIBits(HDC, HBITMAP, UINT, UINT, void*, BITMAPINFO*, UINT);
LONG GetBitmapBits(HBITMAP, LONG, void*);
int GetObjectW(HGDIOBJ, int, void*);
#define GetObject GetObjectW
BOOL AlphaBlend(HDC, int, int, int, int, HDC, int, int, int, int, BLENDFUNCTION);
BOOL GradientFill(HDC, void*, ULONG, void*, ULONG, ULONG);
BOOL PatBlt(HDC, int, int, int, int, DWORD);
BOOL PlgBlt(HDC, const POINT*, HDC, int, int, int, int, HBITMAP, int, int);
int SetStretchBltMode(HDC, int);
int SetBkMode(HDC, int);
COLORREF SetBkColor(HDC, COLORREF);
COLORREF SetTextColor(HDC, COLORREF);
COLORREF SetDCBrushColor(HDC, COLORREF);
COLORREF SetDCPenColor(HDC, COLORREF);
UINT SetTextAlign(HDC, UINT);
BOOL TextOutW(HDC, int, int, LPCWSTR, int);
int DrawTextW(HDC, LPCWSTR, int, LPRECT, UINT);
BOOL GetTextExtentPoint32W(HDC, LPCWSTR, int, LPSIZE);
BOOL GetTextMetricsW(HDC, TEXTMETRICW*);
int GetTextFaceW(HDC, int, LPWSTR);
int SaveDC(HDC);
BOOL RestoreDC(HDC, int);
int IntersectClipRect(HDC, int, int, int, int);
int SelectClipRgn(HDC, HRGN);
int ExcludeClipRect(HDC, int, int, int, int);   // v0.9.8: the bars around the picture; a no-op here
HRGN CreateRectRgn(int, int, int, int);
BOOL SetViewportOrgEx(HDC, int, int, LPPOINT);
BOOL GdiFlush(void);
int SetDIBits(HDC, HBITMAP, UINT, UINT, const void*, const BITMAPINFO*, UINT);
int GetDeviceCaps(HDC, int);
#define LOGPIXELSX 88
#define LOGPIXELSY 90
#define HORZRES 8
#define VERTRES 10
BOOL InvalidateRect(HWND, const RECT*, BOOL);
BOOL UpdateWindow(HWND);
BOOL ValidateRect(HWND, const RECT*);
HDC BeginPaint(HWND, PAINTSTRUCT*);
BOOL EndPaint(HWND, const PAINTSTRUCT*);

// ---- windows and messages ----
typedef LRESULT (CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct tagWNDCLASSW { UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCWSTR lpszMenuName, lpszClassName; } WNDCLASSW;
typedef struct tagWNDCLASSEXW { UINT cbSize, style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCWSTR lpszMenuName, lpszClassName; HICON hIconSm; } WNDCLASSEXW;
typedef struct tagMSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;
typedef struct tagMINMAXINFO { POINT ptReserved, ptMaxSize, ptMaxPosition, ptMinTrackSize, ptMaxTrackSize; } MINMAXINFO;
typedef struct tagMONITORINFO { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; } MONITORINFO;
typedef struct tagMONITORINFOEXW { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; WCHAR szDevice[32]; } MONITORINFOEXW;
typedef struct _devicemodeW { WCHAR dmDeviceName[32]; WORD dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra; DWORD dmFields; POINT dmPosition; DWORD dmDisplayOrientation, dmDisplayFixedOutput; short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate; WCHAR dmFormName[32]; WORD dmLogPixels; DWORD dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency; } DEVMODEW;
typedef struct _DISPLAY_DEVICEW { DWORD cb; WCHAR DeviceName[32]; WCHAR DeviceString[128]; DWORD StateFlags; WCHAR DeviceID[128]; WCHAR DeviceKey[128]; } DISPLAY_DEVICEW;
typedef BOOL (CALLBACK *MONITORENUMPROC)(HMONITOR, HDC, LPRECT, LPARAM);
typedef struct tagRAWINPUTDEVICE { WORD usUsagePage, usUsage; DWORD dwFlags; HWND hwndTarget; } RAWINPUTDEVICE;
typedef struct tagRAWINPUTHEADER { DWORD dwType, dwSize; HANDLE hDevice; WPARAM wParam; } RAWINPUTHEADER;
typedef struct tagRAWMOUSE { WORD usFlags; union { ULONG ulButtons; struct { WORD usButtonFlags, usButtonData; }; }; ULONG ulRawButtons; LONG lLastX, lLastY; ULONG ulExtraInformation; } RAWMOUSE;
typedef struct tagRAWKEYBOARD { WORD MakeCode, Flags, Reserved, VKey; UINT Message; ULONG ExtraInformation; } RAWKEYBOARD;
typedef struct tagRAWINPUT { RAWINPUTHEADER header; union { RAWMOUSE mouse; RAWKEYBOARD keyboard; } data; } RAWINPUT;
#define RIM_TYPEMOUSE 0
#define RIM_TYPEKEYBOARD 1
#define RID_INPUT 0x10000003
#define RIDEV_REMOVE 1
#define RIDEV_INPUTSINK 0x100
#define MOUSE_MOVE_RELATIVE 0
#define MOUSE_MOVE_ABSOLUTE 1
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((HANDLE)(intptr_t)-4)
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE ((HANDLE)(intptr_t)-3)
#define DISPLAY_DEVICE_PRIMARY_DEVICE 4
#define DISPLAY_DEVICE_ATTACHED_TO_DESKTOP 1
#define MONITORINFOF_PRIMARY 1
#define MONITOR_DEFAULTTONEAREST 2
#define MONITOR_DEFAULTTOPRIMARY 1
#define ENUM_CURRENT_SETTINGS ((DWORD)-1)
#define DM_PELSWIDTH 0x80000
#define DM_PELSHEIGHT 0x100000
#define DM_BITSPERPEL 0x40000
#define DM_DISPLAYFREQUENCY 0x400000
#define CDS_FULLSCREEN 4
#define DISP_CHANGE_SUCCESSFUL 0
#define CW_USEDEFAULT ((int)0x80000000)
#define WS_OVERLAPPED 0
#define WS_POPUP 0x80000000L
#define WS_VISIBLE 0x10000000L
#define WS_CAPTION 0x00C00000L
#define WS_SYSMENU 0x00080000L
#define WS_THICKFRAME 0x00040000L
#define WS_MINIMIZEBOX 0x00020000L
#define WS_MAXIMIZEBOX 0x00010000L
#define WS_OVERLAPPEDWINDOW (WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX)
#define WS_EX_APPWINDOW 0x40000
#define WS_EX_TOPMOST 8
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GWLP_USERDATA (-21)
#define SWP_NOSIZE 1
#define SWP_NOMOVE 2
#define SWP_NOZORDER 4
#define SWP_NOACTIVATE 0x10
#define SWP_FRAMECHANGED 0x20
#define SWP_SHOWWINDOW 0x40
#define SWP_NOOWNERZORDER 0x200
#define HWND_TOP ((HWND)0)
#define HWND_TOPMOST ((HWND)(intptr_t)-1)
#define HWND_NOTOPMOST ((HWND)(intptr_t)-2)
#define SW_HIDE 0
#define SW_SHOWNORMAL 1
#define SW_SHOW 5
#define SW_MAXIMIZE 3
#define SW_RESTORE 9
#define SW_MINIMIZE 6
#define SW_SHOWNOACTIVATE 4
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SM_CXVIRTUALSCREEN 78
#define SM_CYVIRTUALSCREEN 79
#define SM_XVIRTUALSCREEN 76
#define SM_YVIRTUALSCREEN 77
#define PM_NOREMOVE 0
#define PM_REMOVE 1
#define QS_ALLINPUT 0x4FF
#define MWMO_INPUTAVAILABLE 4
DWORD MsgWaitForMultipleObjectsEx(DWORD, const HANDLE*, DWORD, DWORD, DWORD);
BOOL EqualRect(const RECT*, const RECT*);
BOOL PtInRect(const RECT*, POINT);
BOOL SetRect(LPRECT, int, int, int, int);
BOOL OffsetRect(LPRECT, int, int);
BOOL InflateRect(LPRECT, int, int);
BOOL IntersectRect(LPRECT, const RECT*, const RECT*);
#define IDC_ARROW ((LPCWSTR)32512)
#define IDI_APPLICATION ((LPCWSTR)32512)
#define MB_OK 0
#define MB_ICONERROR 0x10
#define MB_ICONWARNING 0x30
#define CF_UNICODETEXT 13
#define GMEM_MOVEABLE 2
#define USER_DEFAULT_SCREEN_DPI 96
enum { WM_NULL=0, WM_CREATE=1, WM_DESTROY=2, WM_MOVE=3, WM_SIZE=5, WM_ACTIVATE=6, WM_SETFOCUS=7, WM_KILLFOCUS=8,
       WM_ENABLE=0x0A, WM_PAINT=0x0F, WM_CLOSE=0x10, WM_QUIT=0x12, WM_ERASEBKGND=0x14, WM_SHOWWINDOW=0x18,
       WM_ACTIVATEAPP=0x1C, WM_SETCURSOR=0x20, WM_GETMINMAXINFO=0x24, WM_WINDOWPOSCHANGED=0x47, WM_NCHITTEST=0x84,
       WM_INPUT=0xFF, WM_KEYDOWN=0x100, WM_KEYUP=0x101, WM_CHAR=0x102, WM_SYSKEYDOWN=0x104, WM_SYSKEYUP=0x105,
       WM_SYSCHAR=0x106, WM_SYSCOMMAND=0x112, WM_TIMER=0x113, WM_MOUSEMOVE=0x200, WM_LBUTTONDOWN=0x201,
       WM_LBUTTONUP=0x202, WM_LBUTTONDBLCLK=0x203, WM_RBUTTONDOWN=0x204, WM_RBUTTONUP=0x205, WM_MBUTTONDOWN=0x207,
       WM_MBUTTONUP=0x208, WM_MOUSEWHEEL=0x20A, WM_XBUTTONDOWN=0x20B, WM_XBUTTONUP=0x20C, WM_MOUSEHWHEEL=0x20E,
       WM_CAPTURECHANGED=0x215, WM_ENTERSIZEMOVE=0x231, WM_EXITSIZEMOVE=0x232, WM_DPICHANGED=0x2E0,
       WM_DISPLAYCHANGE=0x7E, WM_USER=0x400, WM_APP=0x8000 };
#define SIZE_MINIMIZED 1
#define SIZE_MAXIMIZED 2
#define SIZE_RESTORED 0
#define WA_INACTIVE 0
#define SC_KEYMENU 0xF100
#define SC_SCREENSAVE 0xF140
#define SC_MONITORPOWER 0xF170
#define HTCLIENT 1
#define MK_LBUTTON 1
#define MK_RBUTTON 2
#define MAPVK_VK_TO_VSC 0

ATOM RegisterClassW(const WNDCLASSW*);
ATOM RegisterClassExW(const WNDCLASSEXW*);
HWND CreateWindowExW(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
HWND CreateWindowW(LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
BOOL DestroyWindow(HWND);
LRESULT DefWindowProcW(HWND, UINT, WPARAM, LPARAM);
BOOL ShowWindow(HWND, int);
BOOL SetForegroundWindow(HWND);
HWND GetForegroundWindow(void);
HWND GetActiveWindow(void);
HWND SetFocus(HWND);
BOOL IsWindowVisible(HWND);
BOOL IsIconic(HWND);
BOOL IsZoomed(HWND);
BOOL GetClientRect(HWND, LPRECT);
BOOL GetWindowRect(HWND, LPRECT);
BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT);
BOOL MoveWindow(HWND, int, int, int, int, BOOL);
LONG_PTR GetWindowLongPtrW(HWND, int);
LONG_PTR SetWindowLongPtrW(HWND, int, LONG_PTR);
BOOL SetWindowTextW(HWND, LPCWSTR);
BOOL AdjustWindowRect(LPRECT, DWORD, BOOL);
BOOL AdjustWindowRectEx(LPRECT, DWORD, BOOL, DWORD);
BOOL AdjustWindowRectExForDpi(LPRECT, DWORD, BOOL, DWORD, UINT);
BOOL ClientToScreen(HWND, LPPOINT);
BOOL ScreenToClient(HWND, LPPOINT);
BOOL PeekMessageW(MSG*, HWND, UINT, UINT, UINT);
BOOL GetMessageW(MSG*, HWND, UINT, UINT);
BOOL TranslateMessage(const MSG*);
LRESULT DispatchMessageW(const MSG*);
BOOL PostMessageW(HWND, UINT, WPARAM, LPARAM);
LRESULT SendMessageW(HWND, UINT, WPARAM, LPARAM);
void PostQuitMessage(int);
HWND SetCapture(HWND);
BOOL ReleaseCapture(void);
HWND GetCapture(void);
BOOL ClipCursor(const RECT*);
int ShowCursor(BOOL);
HCURSOR SetCursor(HCURSOR);
HCURSOR LoadCursorW(HINSTANCE, LPCWSTR);
#define LoadCursor LoadCursorW
HICON LoadIconW(HINSTANCE, LPCWSTR);
BOOL GetCursorPos(LPPOINT);
BOOL SetCursorPos(int, int);
short GetAsyncKeyState(int);
short GetKeyState(int);
UINT MapVirtualKeyW(UINT, UINT);
int GetKeyNameTextW(LONG, LPWSTR, int);
int GetSystemMetrics(int);
int MessageBoxA(HWND, LPCSTR, LPCSTR, UINT);
int MessageBoxW(HWND, LPCWSTR, LPCWSTR, UINT);
BOOL RegisterRawInputDevices(const RAWINPUTDEVICE*, UINT, UINT);
UINT GetRawInputData(HRAWINPUT, UINT, LPVOID, UINT*, UINT);
BOOL EnumDisplayMonitors(HDC, LPCRECT, MONITORENUMPROC, LPARAM);
BOOL GetMonitorInfoW(HMONITOR, MONITORINFO*);
HMONITOR MonitorFromWindow(HWND, DWORD);
BOOL EnumDisplayDevicesW(LPCWSTR, DWORD, DISPLAY_DEVICEW*, DWORD);
BOOL EnumDisplaySettingsW(LPCWSTR, DWORD, DEVMODEW*);
LONG ChangeDisplaySettingsExW(LPCWSTR, DEVMODEW*, HWND, DWORD, LPVOID);
BOOL SetProcessDPIAware(void);
BOOL SetProcessDpiAwarenessContext(HANDLE);
UINT GetDpiForWindow(HWND);
HRESULT GetDpiForMonitor(HMONITOR, int, UINT*, UINT*);
#define MDT_EFFECTIVE_DPI 0
BOOL OpenClipboard(HWND);
BOOL CloseClipboard(void);
BOOL EmptyClipboard(void);
HANDLE GetClipboardData(UINT);
HANDLE SetClipboardData(UINT, HANDLE);
HGLOBAL GlobalAlloc(UINT, SIZE_T);
LPVOID GlobalLock(HGLOBAL);
BOOL GlobalUnlock(HGLOBAL);
SIZE_T GlobalSize(HGLOBAL);
HGLOBAL GlobalFree(HGLOBAL);
HLOCAL LocalFree(HLOCAL);
HINSTANCE ShellExecuteW(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, int);
LPWSTR GetCommandLineW(void);
LPWSTR* CommandLineToArgvW(LPCWSTR, int*);

// virtual keys
enum { VK_LBUTTON=1, VK_RBUTTON=2, VK_CANCEL=3, VK_MBUTTON=4, VK_XBUTTON1=5, VK_XBUTTON2=6, VK_BACK=8, VK_TAB=9,
       VK_CLEAR=0x0C, VK_RETURN=0x0D, VK_SHIFT=0x10, VK_CONTROL=0x11, VK_MENU=0x12, VK_PAUSE=0x13, VK_CAPITAL=0x14,
       VK_ESCAPE=0x1B, VK_SPACE=0x20, VK_PRIOR=0x21, VK_NEXT=0x22, VK_END=0x23, VK_HOME=0x24, VK_LEFT=0x25,
       VK_UP=0x26, VK_RIGHT=0x27, VK_DOWN=0x28, VK_SNAPSHOT=0x2C, VK_INSERT=0x2D, VK_DELETE=0x2E, VK_LWIN=0x5B,
       VK_RWIN=0x5C, VK_APPS=0x5D, VK_NUMPAD0=0x60, VK_NUMPAD1, VK_NUMPAD2, VK_NUMPAD3, VK_NUMPAD4, VK_NUMPAD5,
       VK_NUMPAD6, VK_NUMPAD7, VK_NUMPAD8, VK_NUMPAD9, VK_MULTIPLY=0x6A, VK_ADD=0x6B, VK_SEPARATOR=0x6C,
       VK_SUBTRACT=0x6D, VK_DECIMAL=0x6E, VK_DIVIDE=0x6F, VK_F1=0x70, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7, VK_F8,
       VK_F9, VK_F10, VK_F11, VK_F12, VK_NUMLOCK=0x90, VK_SCROLL=0x91, VK_LSHIFT=0xA0, VK_RSHIFT=0xA1,
       VK_LCONTROL=0xA2, VK_RCONTROL=0xA3, VK_LMENU=0xA4, VK_RMENU=0xA5, VK_OEM_1=0xBA, VK_OEM_PLUS=0xBB,
       VK_OEM_COMMA=0xBC, VK_OEM_MINUS=0xBD, VK_OEM_PERIOD=0xBE, VK_OEM_2=0xBF, VK_OEM_3=0xC0, VK_OEM_4=0xDB,
       VK_OEM_5=0xDC, VK_OEM_6=0xDD, VK_OEM_7=0xDE, VK_OEM_102=0xE2 };

// ---- kernel ----
typedef struct _CRITICAL_SECTION { void* impl; } CRITICAL_SECTION;
typedef struct _SECURITY_ATTRIBUTES { DWORD nLength; LPVOID lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES;
typedef struct _WIN32_FILE_ATTRIBUTE_DATA { DWORD dwFileAttributes; FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime; DWORD nFileSizeHigh, nFileSizeLow; } WIN32_FILE_ATTRIBUTE_DATA;
typedef enum { GetFileExInfoStandard } GET_FILEEX_INFO_LEVELS;
typedef struct _MEMORYSTATUSEX { DWORD dwLength, dwMemoryLoad; ULONGLONG ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual, ullAvailVirtual, ullAvailExtendedVirtual; } MEMORYSTATUSEX;
typedef struct _SYSTEM_INFO { WORD wProcessorArchitecture, wReserved; DWORD dwPageSize; LPVOID lpMinimumApplicationAddress, lpMaximumApplicationAddress; DWORD_PTR dwActiveProcessorMask; DWORD dwNumberOfProcessors, dwProcessorType, dwAllocationGranularity; WORD wProcessorLevel, wProcessorRevision; } SYSTEM_INFO;
typedef struct _OSVERSIONINFOW { DWORD dwOSVersionInfoSize, dwMajorVersion, dwMinorVersion, dwBuildNumber, dwPlatformId; WCHAR szCSDVersion[128]; } OSVERSIONINFOW;
typedef struct _STARTUPINFOW { DWORD cb; LPWSTR lpReserved, lpDesktop, lpTitle; DWORD dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags; WORD wShowWindow, cbReserved2; LPBYTE lpReserved2; HANDLE hStdInput, hStdOutput, hStdError; } STARTUPINFOW;
typedef struct _PROCESS_INFORMATION { HANDLE hProcess, hThread; DWORD dwProcessId, dwThreadId; } PROCESS_INFORMATION;
#define CP_UTF8 65001
#define CP_ACP 0
#define GENERIC_READ 0x80000000
#define GENERIC_WRITE 0x40000000
#define FILE_APPEND_DATA 4
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define FILE_SHARE_DELETE 4
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_FLAG_WRITE_THROUGH 0x80000000
#define MOVEFILE_REPLACE_EXISTING 1
#define MOVEFILE_WRITE_THROUGH 8
#define ERROR_SUCCESS 0
#define ERROR_ALREADY_EXISTS 183
#define ERROR_FILE_NOT_FOUND 2
#define INFINITE 0xFFFFFFFF
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 2
#define TIMER_ALL_ACCESS 0x1F0003
#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x800
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 4
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 2
#define CREATE_NO_WINDOW 0x08000000
#define PIPE_ACCESS_DUPLEX 3
#define PIPE_TYPE_BYTE 0
#define PIPE_WAIT 0
#define THREAD_PRIORITY_HIGHEST 2

ULONGLONG GetTickCount64(void);
DWORD GetTickCount(void);
BOOL QueryPerformanceCounter(LARGE_INTEGER*);
BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
void Sleep(DWORD);
void GetLocalTime(SYSTEMTIME*);
void GetSystemTime(SYSTEMTIME*);
void GetSystemTimeAsFileTime(FILETIME*);
LONG CompareFileTime(const FILETIME*, const FILETIME*);
DWORD GetCurrentProcessId(void);
DWORD GetCurrentThreadId(void);
HANDLE GetCurrentProcess(void);
HANDLE GetCurrentThread(void);
BOOL SetThreadPriority(HANDLE, int);
DWORD GetLastError(void);
void SetLastError(DWORD);
BOOL CloseHandle(HANDLE);
HMODULE GetModuleHandleW(LPCWSTR);
BOOL GetModuleHandleExW(DWORD, LPCWSTR, HMODULE*);
DWORD GetModuleFileNameW(HMODULE, LPWSTR, DWORD);
HMODULE LoadLibraryExW(LPCWSTR, HANDLE, DWORD);
HMODULE LoadLibraryW(LPCWSTR);
FARPROC GetProcAddress(HMODULE, LPCSTR);
BOOL FreeLibrary(HMODULE);
DWORD GetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD);
wchar_t* _wgetenv(const wchar_t*);
BOOL GetUserNameW(LPWSTR, LPDWORD);
DWORD GetVersion(void);
void GetNativeSystemInfo(SYSTEM_INFO*);
BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX*);
int WideCharToMultiByte(UINT, DWORD, LPCWSTR, int, LPSTR, int, LPCSTR, BOOL*);
int MultiByteToWideChar(UINT, DWORD, LPCSTR, int, LPWSTR, int);
HANDLE CreateFileW(LPCWSTR, DWORD, DWORD, SECURITY_ATTRIBUTES*, DWORD, DWORD, HANDLE);
BOOL WriteFile(HANDLE, LPCVOID, DWORD, LPDWORD, void*);
BOOL ReadFile(HANDLE, LPVOID, DWORD, LPDWORD, void*);
BOOL FlushFileBuffers(HANDLE);
BOOL CreateDirectoryW(LPCWSTR, SECURITY_ATTRIBUTES*);
BOOL CopyFileW(LPCWSTR, LPCWSTR, BOOL);
BOOL MoveFileExW(LPCWSTR, LPCWSTR, DWORD);
BOOL DeleteFileW(LPCWSTR);
BOOL GetFileAttributesExW(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
void InitializeCriticalSection(CRITICAL_SECTION*);
void DeleteCriticalSection(CRITICAL_SECTION*);
void EnterCriticalSection(CRITICAL_SECTION*);
void LeaveCriticalSection(CRITICAL_SECTION*);
LONG InterlockedExchange(volatile LONG*, LONG);
LONG InterlockedIncrement(volatile LONG*);
LONG InterlockedDecrement(volatile LONG*);
HANDLE CreateEventW(SECURITY_ATTRIBUTES*, BOOL, BOOL, LPCWSTR);
BOOL SetEvent(HANDLE);
BOOL ResetEvent(HANDLE);
DWORD WaitForSingleObject(HANDLE, DWORD);
HANDLE CreateWaitableTimerW(SECURITY_ATTRIBUTES*, BOOL, LPCWSTR);
HANDLE CreateWaitableTimerExW(SECURITY_ATTRIBUTES*, LPCWSTR, DWORD, DWORD);
BOOL SetWaitableTimer(HANDLE, const LARGE_INTEGER*, LONG, void*, LPVOID, BOOL);
BOOL CreateProcessW(LPCWSTR, LPWSTR, SECURITY_ATTRIBUTES*, SECURITY_ATTRIBUTES*, BOOL, DWORD, LPVOID, LPCWSTR, STARTUPINFOW*, PROCESS_INFORMATION*);
BOOL TerminateProcess(HANDLE, UINT);
BOOL GetExitCodeProcess(HANDLE, LPDWORD);
HANDLE CreateNamedPipeW(LPCWSTR, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, SECURITY_ATTRIBUTES*);
BOOL ConnectNamedPipe(HANDLE, void*);
BOOL PeekNamedPipe(HANDLE, LPVOID, DWORD, LPDWORD, LPDWORD, LPDWORD);
BOOL GetNamedPipeClientProcessId(HANDLE, ULONG*);
BOOL SetThreadStackGuarantee(ULONG*);
HRESULT CoInitializeEx(LPVOID, DWORD);
void CoUninitialize(void);
HRESULT CoCreateGuid(GUID*);
#define COINIT_MULTITHREADED 0
#define COINIT_APARTMENTTHREADED 2
#define _wfopen(p,m) compat_wfopen(p,m)
FILE* compat_wfopen(const wchar_t*, const wchar_t*);
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _wcsicmp wcscasecmp
#define _wcsnicmp wcsncasecmp
#define __debugbreak() ((void)0)
#define OutputDebugStringA(s) ((void)0)
#define OutputDebugStringW(s) ((void)0)

// std::filesystem::path is narrow on Linux: the same calls with its c_str()
HANDLE CreateFileW(const char*, DWORD, DWORD, SECURITY_ATTRIBUTES*, DWORD, DWORD, HANDLE);
BOOL CreateDirectoryW(const char*, SECURITY_ATTRIBUTES*);
BOOL CopyFileW(const char*, const char*, BOOL);
BOOL MoveFileExW(const char*, const char*, DWORD);
BOOL DeleteFileW(const char*);
BOOL GetFileAttributesExW(const char*, GET_FILEEX_INFO_LEVELS, LPVOID);
FILE* compat_wfopen(const char*, const wchar_t*);
HINSTANCE ShellExecuteW(HWND, LPCWSTR, const char*, LPCWSTR, LPCWSTR, int);
// the Microsoft safe printf: the array form (the host's only use, numbers only)
template <size_t N, class... A> int swprintf_s(wchar_t (&b)[N], const wchar_t* f, A... a) { return swprintf(b, N, f, a...); }
#define sprintf_s snprintf
#define _snprintf snprintf
