#pragma once

#include "../../sdk/include/inputsystem/iinputsystem.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2::inputsystem {

struct SDLJoystickSlot_t {
    void* m_pJoystick{nullptr};
    int32_t m_nInstanceId{-1};
    uint32_t m_nPrevButtonMask{0};
    uint8_t m_nPrevHatState{0};
    int16_t m_nPrevAxes[6]{};
};

class CInputSystem {
public:
    CInputSystem();
    ~CInputSystem();

    // IAppSystem lifecycle
    bool Connect(void* (*factory)(const char*, int*));
    void Disconnect();
    int Init();
    void Shutdown();

    // Window & focus management
    void AttachToWindow(PlatWindow_t hWnd);
    void DetachFromWindow(PlatWindow_t hWnd);
    bool IsWindowAttached(PlatWindow_t hWnd) const;
    void SetWindowFlags(uint32_t nMask, bool bSet);
    void OnAppActivationChanged(bool bActive, PlatWindow_t hWnd);
    void UpdateCaptureOnFocusChange();
    void EnableMouseCapture(PlatWindow_t hWnd);
    void UpdateCursorClipOnFocusChange();
    void SetCursorClip(PlatWindow_t hWnd);
    void SetRelativeMouseMode(bool bEnable);

    // Event polling & dispatch
    void PollInputState(bool bIsInGame);
    void PollInputState_SDL();
    void ProcessSDLEvent(const void* pSDLEvent);
    void SleepUntilInput(int nMaxSleepTimeMS);
    void SampleDevices();
    void PostEvent(const InputEvent_t& event);
    InputEvent_t* PostEvent(InputEventType_t type, int nTick, int nData, int nData2, int nData3);
    void PostButtonPressedEvent(InputEventType_t type, PlatWindow_t win, int nTick, ButtonCode_t code, int nRepeat);
    void PostButtonReleasedEvent(InputEventType_t type, PlatWindow_t win, int nTick, ButtonCode_t code, int nRepeat);
    double GetEventTimeSeconds(uint64_t sdlTimestampNS) const;

    // Input state & listeners
    void ResetInputState();
    void ReleaseAllButtons(PlatWindow_t hWnd);
    void ReleaseMouseButtons(PlatWindow_t hWnd);
    void CopyInputState(InputState_t* pDest, const InputState_t* pSrc, bool bCopyEvents);
    void AddInputEventListener(IInputEventListener* pListener);
    void RemoveInputEventListener(IInputEventListener* pListener);
    void AddAuxiliaryEventListener(void* pListener);
    void RemoveAuxiliaryEventListener(void* pListener);

    // Keycode / Scancode / Localization
    ButtonCode_t StringToButtonCode(const char* pString) const;
    char ButtonCodeToChar(const InputEvent_t& event) const;
    ButtonCode_t SDLKeyCodeToButtonCode(int32_t sdlKey) const;
    const char* GetKeyNameFromKeyCode(int32_t sdlKey) const;
    int32_t GetKeyCodeFromName(const char* pName) const;
    void RefreshLocalizedButtonNames();
    void SetButtonCodeMode(bool bScancodeMode);
    void OnKeymapChanged();

    // Cursor & DPI scaling
    void InitDefaultCursors();
    InputCursorHandle_t LoadCursorFromFile(const char* pFileName, const char* pPathID);
    void UnloadCursor(InputCursorHandle_t hCursor);
    void SetCursorIcon(InputCursorHandle_t hCursor, bool bForce);
    void EnableCursor(bool bEnable);
    bool ScaleCursorEntry(CursorEntry_t* pEntry, const char* pName);
    void SetCursorScale(float flScale);
    void UpdateCursorScaleForWindow();
    void GetCursorPosition(float* x, float* y, PlatWindow_t hWnd) const;
    void SetCursorPosition(float x, float y, PlatWindow_t hWnd);
    void SetCursorCoordinateBias(PlatWindow_t hWnd, float bx, float by, float sx, float sy);
    void SpewCursorState() const;

    // Joysticks & IME
    void PollSDLJoysticks();
    void DisconnectSDLJoystick(int32_t nInstanceId);
    void DispatchJoystickButtonEvents(int32_t nJoyIdx);
    void SetIMEEnabled(bool bEnable);
    void SetTextInputRect(int x, int y, int w, int h);
    void ResetTextInput();
    void InitIMEWindow();

    // Reconstructed binary member offsets (inputsystem.dll build 27045800)
    bool m_bScancodeMode{false};        // +0x50
    bool m_bButtonCodeModeLocked{false}; // +0x51
    bool m_bCursorEnabled{true};        // +0x53
    bool m_bRelativeMouseMode{false};   // +0x54
    float m_flCoordBiasX{0.0f};         // +0x58
    float m_flCoordBiasY{0.0f};         // +0x5C
    float m_flCoordScaleX{1.0f};        // +0x60
    float m_flCoordScaleY{1.0f};        // +0x64
    uint32_t m_nWindowFlags{0};         // +0x70
    std::array<InputCursorHandle_t, 26> m_DefaultCursors{}; // +0x4CA..+0x4E3
    std::array<InputState_t, 2> m_InputState{};
    int32_t m_nActiveStateIndex{0};
    std::vector<InputEvent_t> m_EventQueue;     // +0x1280
    bool m_bEventPosted{false};
    PlatWindow_t m_hCaptureWindow{nullptr};     // +0x2640
    PlatWindow_t m_hClipWindow{nullptr};        // +0x2648
    float m_flCursorScale{1.0f};                // +0x2868
    InputCursorHandle_t m_hActiveCursor{INPUT_CURSOR_HANDLE_INVALID}; // +0x2870
    std::vector<PlatWindow_t> m_AttachedWindows;
    std::vector<CursorEntry_t*> m_CursorEntries;
    std::vector<IInputEventListener*> m_EventListeners;
    std::vector<void*> m_AuxListeners;
    std::array<SDLJoystickSlot_t, 4> m_Joysticks{};
    std::unordered_map<int32_t, ButtonCode_t> m_SDLKeyToButtonCode;
    bool m_bAppActive{true};
    bool m_bIMEEnabled{false};
    PlatWindow_t m_hIMEWindow{nullptr};

private:
    void InitInternal();
    void InitScanCodeToButtonCodeTables();
    void InitUSKeyboardLayoutMapping();
    void InitSDLKeyCodeRBTree();
    void InitSDLScancodeTables();
    void BuildLocalizedButtonNames(bool bScancodeMode);
};

class CInputStackSystem {
public:
    ~CInputStackSystem();

    bool Connect(void* (*factory)(const char*, int*));
    bool Init();
    InputContext_t* PushInputContext(const char* pName, uint32_t nFlags);
    void PopInputContext();
    bool RemoveInputContext(InputContext_t* pContext);
    bool MoveContextAbove(InputContext_t* pContext, InputContext_t* pTarget);
    bool MoveContextBelow(InputContext_t* pContext, InputContext_t* pTarget);
    bool IsTopmostEnabledContext(InputContext_t* pContext, uint32_t nFlags) const;
    void UpdateContextState(uint32_t nDirtyFlags);
    void SpewInputStack() const;

    std::vector<InputContext_t*> m_ContextStack; // +0x28/+0x30
    CInputSystem* m_pInputSystem{nullptr};
};

} // namespace cs2::inputsystem
