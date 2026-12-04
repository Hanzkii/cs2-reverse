#pragma once

#include <cstdint>
#include <cstddef>

namespace cs2::inputsystem {

using PlatWindow_t = void*;
using InputCursorHandle_t = uint32_t;
constexpr InputCursorHandle_t INPUT_CURSOR_HANDLE_INVALID = 0xFFFFFFFFu;

enum class InputEventType_t : int32_t {
    IE_ButtonPressed = 0,
    IE_ButtonReleased = 1,
    IE_ButtonDoubleClicked = 2,
    IE_AnalogValueChanged = 3,
    IE_ButtonPressedRepeating = 4,
    IE_CursorPositionChanged = 5,
    IE_Quit = 0x64,
    IE_ControllerInserted = 0x67,
    IE_ControllerUnplugged = 0x68,
    IE_AppActivationChanged = 0x69,
    IE_KeymapChanged = 0xCB
};

enum class ButtonCode_t : int32_t {
    BUTTON_CODE_INVALID = -1,
    BUTTON_CODE_NONE = 0,
    KEY_FIRST = 0,
    KEY_NONE = 0,
    KEY_0 = 1,
    KEY_A = 11,
    KEY_Z = 36,
    KEY_LAST = 0x13C,
    MOUSE_FIRST = 0x13D,
    MOUSE_LEFT = 0x13D,
    MOUSE_RIGHT = 0x13E,
    MOUSE_MIDDLE = 0x13F,
    MOUSE_4 = 0x140,
    MOUSE_5 = 0x141,
    MOUSE_WHEEL_UP = 0x142,
    MOUSE_WHEEL_DOWN = 0x143,
    MOUSE_LAST = 0x143,
    JOYSTICK_FIRST = 0x144,
    KEY_COUNT = 0x204
};

enum class StandardCursor_t : uint32_t {
    DC_USER = 0,
    DC_NONE,
    DC_ARROW,
    DC_IBEAM,
    DC_HOURGLASS,
    DC_WAITARROW,
    DC_CROSSHAIR,
    DC_UP,
    DC_SIZENWSE,
    DC_SIZENESW,
    DC_SIZEWE,
    DC_SIZENS,
    DC_SIZEALL,
    DC_NO,
    DC_HAND,
    DC_MAX = 26
};

enum class InputModifierMask_t : uint8_t {
    NONE  = 0,
    SHIFT = 1 << 0,
    CTRL  = 1 << 1,
    ALT   = 1 << 2,
    GUI   = 1 << 3
};

/// 0x38-byte event packet queued into InputState_t::m_Events (+0x1280 in CInputSystem).
struct alignas(8) InputEvent_t {
    InputEventType_t m_nType{InputEventType_t::IE_ButtonPressed};
    int32_t m_nTick{0};
    int32_t m_nData{0};
    int32_t m_nData2{0};
    int32_t m_nData3{0};
    uint32_t m_nPad0{0};
    PlatWindow_t m_hWnd{nullptr};
    double m_flEventTimeSec{0.0};
    uint64_t m_nReserved[2]{0, 0};
};
static_assert(sizeof(InputEvent_t) == 0x38, "InputEvent_t must match 0x38-byte binary stride");

/// Double-buffered 0x1240-byte input state snapshot swapped during PollInputState(bool).
struct InputState_t {
    uint8_t m_bIsDirty{0};
    uint8_t m_Pad[3]{};
    int32_t m_nEventCount{0};
    uint32_t m_ButtonPressedBits[0x204 / 32 + 1]{};
    int32_t m_nAnalogValues[32]{};
    float m_flCursorX{0.0f};
    float m_flCursorY{0.0f};
    float m_flCursorDeltaX{0.0f};
    float m_flCursorDeltaY{0.0f};
    double m_flLastPollTime{0.0};
    uint8_t m_Reserved[0x1240 - 0x128]{};
};
static_assert(sizeof(InputState_t) == 0x1240, "InputState_t must match 0x1240-byte binary size");

/// 0x30-byte cached cursor entry managed by CInputSystem::LoadCursorFromFile / ScaleCursorEntry.
struct CursorEntry_t {
    void* m_pSDLCursor{nullptr};
    void** m_ppSurfaces{nullptr};
    int32_t m_nSurfaceCount{0};
    int32_t m_nHotX{0};
    int32_t m_nHotY{0};
    int32_t m_nSDLCursorId{-1};
    float m_flLastScale{1.0f};
    uint32_t m_nSymbolId{0xFFFFFFFFu};
    uint64_t m_nReserved{0};
};
static_assert(sizeof(CursorEntry_t) == 0x30, "CursorEntry_t must match 0x30-byte binary size");

/// 0xF8-byte input stack context entry managed by CInputStackSystem.
struct InputContext_t {
    const char* m_pName{nullptr};
    uint32_t m_nFlags{0};
    bool m_bEnabled{true};
    bool m_bCursorVisible{true};
    bool m_bMouseCapture{false};
    bool m_bRelativeMouse{false};
    PlatWindow_t m_hCaptureWindow{nullptr};
    PlatWindow_t m_hClipWindow{nullptr};
    InputCursorHandle_t m_hCursors[26]{};
    bool m_bIMEEnabled{false};
    uint8_t m_Reserved[0xF8 - 0x90]{};
};
static_assert(sizeof(InputContext_t) == 0xF8, "InputContext_t must match 0xF8-byte binary size");

class IInputEventListener {
public:
    virtual ~IInputEventListener() = default;
    virtual void OnInputEvent(const InputEvent_t& event) = 0;
};

/// Interface token: "InputSystemVersion001" (106 virtual slots in inputsystem.dll).
class IInputSystem {
public:
    virtual bool Connect(void* (*factory)(const char*, int*)) = 0;       // [0]
    virtual void Disconnect() = 0;                                       // [1]
    virtual void* QueryInterface(const char* pInterfaceName) = 0;        // [2]
    virtual int Init() = 0;                                              // [3]
    virtual void Shutdown() = 0;                                         // [4]

    virtual void AttachToWindow(PlatWindow_t hWnd) = 0;                  // [11]
    virtual void DetachFromWindow(PlatWindow_t hWnd) = 0;                // [12]
    virtual void PollInputState(bool bIsInGame) = 0;                     // [15]
    virtual void PostEvent(const InputEvent_t& event) = 0;               // [30]
    virtual void SampleDevices() = 0;                                    // [34]
    virtual ButtonCode_t StringToButtonCode(const char* pString) = 0;    // [42]
    virtual void SleepUntilInput(int nMaxSleepTimeMS) = 0;               // [43]
    virtual void GetCursorPosition(float* x, float* y, PlatWindow_t win) = 0; // [47]
    virtual void SetCursorPosition(float x, float y, PlatWindow_t win) = 0;   // [48]
    virtual bool IsWindowAttached(PlatWindow_t hWnd) = 0;                // [49]
    virtual InputCursorHandle_t LoadCursorFromFile(const char* pFileName, const char* pPathID) = 0; // [57]
    virtual void UnloadCursor(InputCursorHandle_t hCursor) = 0;          // [58]
    virtual void SetCursorIcon(InputCursorHandle_t hCursor, bool bForce) = 0; // [59]
    virtual void EnableCursor(bool bEnable) = 0;                         // [61]
    virtual void SetCursorCoordinateBias(PlatWindow_t win, float bx, float by, float sx, float sy) = 0; // [64]
    virtual void EnableMouseCapture(PlatWindow_t win) = 0;               // [65]
    virtual void SetCursorClip(PlatWindow_t win) = 0;                    // [73]
    virtual void SetWindowFlags(uint32_t nMask, bool bSet) = 0;          // [75]
    virtual void SetRelativeMouseMode(bool bEnable) = 0;                 // [76]
    virtual void SpewCursorState() = 0;                                  // [78]
    virtual char ButtonCodeToChar(const InputEvent_t& event) = 0;        // [79]
    virtual ButtonCode_t SDLKeyCodeToButtonCode(int32_t sdlKey) = 0;     // [81]
    virtual const char* GetKeyNameFromKeyCode(int32_t sdlKey) = 0;       // [85]
    virtual int32_t GetKeyCodeFromName(const char* pName) = 0;           // [86]
    virtual void RefreshLocalizedButtonNames() = 0;                      // [89]
    virtual void SetButtonCodeMode(bool bScancodeMode) = 0;              // [91]
    virtual void UpdateCursorScaleForWindow() = 0;                       // [92]
    virtual void SetIMEEnabled(bool bEnable) = 0;                        // [94]
    virtual void SetTextInputRect(int x, int y, int w, int h) = 0;       // [95]
    virtual void ResetTextInput() = 0;                                   // [96]
    virtual void InitIMEWindow() = 0;                                    // [97]
    virtual void PostButtonPressedEvent(InputEventType_t type, PlatWindow_t win, int nTick, ButtonCode_t code, int nRepeat) = 0;  // [98]
    virtual void PostButtonReleasedEvent(InputEventType_t type, PlatWindow_t win, int nTick, ButtonCode_t code, int nRepeat) = 0; // [99]
    virtual void AddInputEventListener(IInputEventListener* pListener) = 0;    // [100]
    virtual void RemoveInputEventListener(IInputEventListener* pListener) = 0; // [101]
    virtual void AddAuxiliaryEventListener(void* pListener) = 0;               // [102]
    virtual void RemoveAuxiliaryEventListener(void* pListener) = 0;            // [103]
    virtual double GetEventTimeSeconds(uint64_t sdlTimestampNS) = 0;           // [104]
};

/// Interface token: "InputStackSystemVersion001" (30 virtual slots in inputsystem.dll).
class IInputStackSystem {
public:
    virtual bool Connect(void* (*factory)(const char*, int*)) = 0;       // [0]
    virtual void Disconnect() = 0;
    virtual void* QueryInterface(const char* pInterfaceName) = 0;
    virtual bool Init() = 0;
    virtual void Shutdown() = 0;
    virtual InputContext_t* PushInputContext(const char* pName, uint32_t nFlags) = 0;
    virtual void PopInputContext() = 0;
    virtual bool RemoveInputContext(InputContext_t* pContext) = 0;
    virtual bool MoveContextAbove(InputContext_t* pContext, InputContext_t* pTarget) = 0;
    virtual bool MoveContextBelow(InputContext_t* pContext, InputContext_t* pTarget) = 0;
    virtual bool IsTopmostEnabledContext(InputContext_t* pContext, uint32_t nFlags) = 0;
    virtual void UpdateContextState(uint32_t nDirtyFlags) = 0;
    virtual void SpewInputStack() = 0;
};

} // namespace cs2::inputsystem
