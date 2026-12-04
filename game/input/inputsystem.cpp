#include "inputsystem.hpp"
#include <algorithm>
#include <cstring>

namespace cs2::inputsystem {

// Reconstructed ConVars registered in inputsystem.dll (.rdata / _dynamic_initializer_for__*)
struct InputSystemConVars {
    float cl_cursor_scale{1.0f};
    bool cl_auto_cursor_scale{true};
    bool cl_input_enable_raw_keyboard{false};
    bool cl_joystick_enabled{true};
    float joy_axisbutton_threshold{0.3f};
};

static InputSystemConVars g_InputConVars;

// Maps SDL keymod bitflags to Source 2 InputModifierMask_t (1|2|4|8)
uint8_t SDLModToButtonMods(uint16_t sdlMod) {
    uint8_t mask = 0;
    if (sdlMod & 0x0003u) mask |= static_cast<uint8_t>(InputModifierMask_t::SHIFT);
    if (sdlMod & 0x00C0u) mask |= static_cast<uint8_t>(InputModifierMask_t::CTRL);
    if (sdlMod & 0x0300u) mask |= static_cast<uint8_t>(InputModifierMask_t::ALT);
    if (sdlMod & 0x0C00u) mask |= static_cast<uint8_t>(InputModifierMask_t::GUI);
    return mask;
}

CInputSystem::CInputSystem() {
    m_DefaultCursors.fill(INPUT_CURSOR_HANDLE_INVALID);
    ResetInputState();
}

CInputSystem::~CInputSystem() {
    Shutdown();
}

bool CInputSystem::Connect(void* (*factory)(const char*, int*)) {
    if (!factory) return false;
    // Binds PanoramaUIEngine001 & IMEManager001 (0x180003570)
    int status = 0;
    (void)factory("PanoramaUIEngine001", &status);
    (void)factory("IMEManager001", &status);
    return true;
}

void CInputSystem::Disconnect() {
    m_EventListeners.clear();
    m_AuxListeners.clear();
}

int CInputSystem::Init() {
    InitInternal();
    return 1;
}

void CInputSystem::InitInternal() {
    // 0x180003280: loads SDL, initializes scancode/keycode tables, joysticks, and SDL message hook
    InitScanCodeToButtonCodeTables();
    InitUSKeyboardLayoutMapping();
    InitSDLKeyCodeRBTree();
    InitSDLScancodeTables();
    InitDefaultCursors();
    BuildLocalizedButtonNames(m_bScancodeMode);
}

void CInputSystem::Shutdown() {
    for (auto* entry : m_CursorEntries) {
        delete entry;
    }
    m_CursorEntries.clear();
    m_AttachedWindows.clear();
    m_hIMEWindow = nullptr;
}

void CInputSystem::AttachToWindow(PlatWindow_t hWnd) {
    if (!hWnd || IsWindowAttached(hWnd)) return;
    m_AttachedWindows.push_back(hWnd);
}

void CInputSystem::DetachFromWindow(PlatWindow_t hWnd) {
    if (!hWnd) return;
    ReleaseAllButtons(hWnd);
    auto it = std::find(m_AttachedWindows.begin(), m_AttachedWindows.end(), hWnd);
    if (it != m_AttachedWindows.end()) {
        m_AttachedWindows.erase(it);
    }
}

bool CInputSystem::IsWindowAttached(PlatWindow_t hWnd) const {
    return std::find(m_AttachedWindows.begin(), m_AttachedWindows.end(), hWnd) != m_AttachedWindows.end();
}

void CInputSystem::SetWindowFlags(uint32_t nMask, bool bSet) {
    if (bSet) {
        m_nWindowFlags |= nMask;
    } else {
        m_nWindowFlags &= ~nMask;
    }
}

void CInputSystem::OnAppActivationChanged(bool bActive, PlatWindow_t hWnd) {
    m_bAppActive = bActive;
    UpdateCaptureOnFocusChange();
    UpdateCursorClipOnFocusChange();
    PostEvent(InputEventType_t::IE_AppActivationChanged, 0, bActive ? 1 : 0, 0, 0);
    (void)hWnd;
}

void CInputSystem::UpdateCaptureOnFocusChange() {
    // 0x18000ad80: SetCapture or ReleaseCapture on m_hCaptureWindow (+0x2640)
}

void CInputSystem::EnableMouseCapture(PlatWindow_t hWnd) {
    m_hCaptureWindow = hWnd;
    UpdateCaptureOnFocusChange();
}

void CInputSystem::UpdateCursorClipOnFocusChange() {
    // 0x18000b030: toggles SDL_SetWindowGrab on m_hClipWindow (+0x2648)
}

void CInputSystem::SetCursorClip(PlatWindow_t hWnd) {
    m_hClipWindow = hWnd;
    UpdateCursorClipOnFocusChange();
}

void CInputSystem::SetRelativeMouseMode(bool bEnable) {
    m_bRelativeMouseMode = bEnable;
}

void CInputSystem::PollInputState(bool bIsInGame) {
    (void)bIsInGame;
    m_nActiveStateIndex ^= 1;
    m_InputState[m_nActiveStateIndex].m_nEventCount = 0;
    m_EventQueue.clear();
    m_bEventPosted = false;
    PollInputState_SDL();
}

void CInputSystem::PollInputState_SDL() {
    // 0x180005500: pumps SDL events, checks foreground focus, samples joysticks
    if (g_InputConVars.cl_joystick_enabled) {
        PollSDLJoysticks();
    }
}

void CInputSystem::ProcessSDLEvent(const void* pSDLEvent) {
    // 0x180006c70: dispatches SDL keyboard (0x300/0x301/0x303/0x304),
    // mouse (0x400..0x403), joystick (0x605/0x606), touch (0x700..0x702), and window events.
    (void)pSDLEvent;
}

void CInputSystem::SleepUntilInput(int nMaxSleepTimeMS) {
    (void)nMaxSleepTimeMS;
}

void CInputSystem::SampleDevices() {
    PollSDLJoysticks();
}

void CInputSystem::PostEvent(const InputEvent_t& event) {
    m_EventQueue.push_back(event);
    m_bEventPosted = true;
    for (auto* listener : m_EventListeners) {
        if (listener) {
            listener->OnInputEvent(event);
        }
    }
}

InputEvent_t* CInputSystem::PostEvent(InputEventType_t type, int nTick, int nData, int nData2, int nData3) {
    InputEvent_t ev{};
    ev.m_nType = type;
    ev.m_nTick = nTick;
    ev.m_nData = nData;
    ev.m_nData2 = nData2;
    ev.m_nData3 = nData3;
    PostEvent(ev);
    return &m_EventQueue.back();
}

void CInputSystem::PostButtonPressedEvent(InputEventType_t type, PlatWindow_t win, int nTick, ButtonCode_t code, int nRepeat) {
    InputEvent_t ev{};
    ev.m_nType = type;
    ev.m_nTick = nTick;
    ev.m_nData = static_cast<int32_t>(code);
    ev.m_nData2 = nRepeat;
    ev.m_hWnd = win;
    PostEvent(ev);
}

void CInputSystem::PostButtonReleasedEvent(InputEventType_t type, PlatWindow_t win, int nTick, ButtonCode_t code, int nRepeat) {
    InputEvent_t ev{};
    ev.m_nType = type;
    ev.m_nTick = nTick;
    ev.m_nData = static_cast<int32_t>(code);
    ev.m_nData2 = nRepeat;
    ev.m_hWnd = win;
    PostEvent(ev);
}

double CInputSystem::GetEventTimeSeconds(uint64_t sdlTimestampNS) const {
    return static_cast<double>(sdlTimestampNS) * 1e-9;
}

void CInputSystem::ResetInputState() {
    for (auto& state : m_InputState) {
        std::memset(&state, 0, sizeof(InputState_t));
    }
    m_EventQueue.clear();
    m_bEventPosted = false;
}

void CInputSystem::ReleaseAllButtons(PlatWindow_t hWnd) {
    for (int code = 0; code < static_cast<int>(ButtonCode_t::KEY_COUNT); ++code) {
        const int word = code >> 5;
        const uint32_t bit = 1u << (code & 31);
        if (m_InputState[m_nActiveStateIndex].m_ButtonPressedBits[word] & bit) {
            m_InputState[m_nActiveStateIndex].m_ButtonPressedBits[word] &= ~bit;
            PostButtonReleasedEvent(InputEventType_t::IE_ButtonReleased, hWnd, 0, static_cast<ButtonCode_t>(code), 0);
        }
    }
}

void CInputSystem::ReleaseMouseButtons(PlatWindow_t hWnd) {
    for (int code = static_cast<int>(ButtonCode_t::MOUSE_FIRST); code <= static_cast<int>(ButtonCode_t::MOUSE_LAST); ++code) {
        const int word = code >> 5;
        const uint32_t bit = 1u << (code & 31);
        if (m_InputState[m_nActiveStateIndex].m_ButtonPressedBits[word] & bit) {
            m_InputState[m_nActiveStateIndex].m_ButtonPressedBits[word] &= ~bit;
            PostButtonReleasedEvent(InputEventType_t::IE_ButtonReleased, hWnd, 0, static_cast<ButtonCode_t>(code), 0);
        }
    }
}

void CInputSystem::CopyInputState(InputState_t* pDest, const InputState_t* pSrc, bool bCopyEvents) {
    if (!pDest || !pSrc) return;
    std::memcpy(pDest, pSrc, sizeof(InputState_t));
    if (!bCopyEvents) {
        pDest->m_nEventCount = 0;
    }
}

void CInputSystem::AddInputEventListener(IInputEventListener* pListener) {
    if (pListener && std::find(m_EventListeners.begin(), m_EventListeners.end(), pListener) == m_EventListeners.end()) {
        m_EventListeners.push_back(pListener);
    }
}

void CInputSystem::RemoveInputEventListener(IInputEventListener* pListener) {
    auto it = std::find(m_EventListeners.begin(), m_EventListeners.end(), pListener);
    if (it != m_EventListeners.end()) {
        m_EventListeners.erase(it);
    }
}

void CInputSystem::AddAuxiliaryEventListener(void* pListener) {
    if (pListener && std::find(m_AuxListeners.begin(), m_AuxListeners.end(), pListener) == m_AuxListeners.end()) {
        m_AuxListeners.push_back(pListener);
    }
}

void CInputSystem::RemoveAuxiliaryEventListener(void* pListener) {
    auto it = std::find(m_AuxListeners.begin(), m_AuxListeners.end(), pListener);
    if (it != m_AuxListeners.end()) {
        m_AuxListeners.erase(it);
    }
}

ButtonCode_t CInputSystem::StringToButtonCode(const char* pString) const {
    if (!pString || !*pString) return ButtonCode_t::BUTTON_CODE_INVALID;
    return ButtonCode_t::BUTTON_CODE_NONE;
}

char CInputSystem::ButtonCodeToChar(const InputEvent_t& event) const {
    if (event.m_nData >= static_cast<int32_t>(ButtonCode_t::KEY_A) &&
        event.m_nData <= static_cast<int32_t>(ButtonCode_t::KEY_Z)) {
        return static_cast<char>('a' + (event.m_nData - static_cast<int32_t>(ButtonCode_t::KEY_A)));
    }
    return '\0';
}

ButtonCode_t CInputSystem::SDLKeyCodeToButtonCode(int32_t sdlKey) const {
    auto it = m_SDLKeyToButtonCode.find(sdlKey);
    return (it != m_SDLKeyToButtonCode.end()) ? it->second : ButtonCode_t::BUTTON_CODE_INVALID;
}

const char* CInputSystem::GetKeyNameFromKeyCode(int32_t sdlKey) const {
    (void)sdlKey;
    return "";
}

int32_t CInputSystem::GetKeyCodeFromName(const char* pName) const {
    (void)pName;
    return 0;
}

void CInputSystem::RefreshLocalizedButtonNames() {
    BuildLocalizedButtonNames(m_bScancodeMode);
}

void CInputSystem::SetButtonCodeMode(bool bScancodeMode) {
    if (m_bButtonCodeModeLocked) return;
    m_bScancodeMode = bScancodeMode;
    OnKeymapChanged();
}

void CInputSystem::OnKeymapChanged() {
    BuildLocalizedButtonNames(m_bScancodeMode);
    for (auto* win : m_AttachedWindows) {
        InputEvent_t ev{};
        ev.m_nType = InputEventType_t::IE_KeymapChanged;
        ev.m_hWnd = win;
        PostEvent(ev);
    }
}

void CInputSystem::InitDefaultCursors() {
    // 0x1800092c0: allocates 26 default system cursor entries (+0x4ca..+0x4e3)
    for (uint32_t i = 0; i < 26; ++i) {
        m_DefaultCursors[i] = i;
    }
}

InputCursorHandle_t CInputSystem::LoadCursorFromFile(const char* pFileName, const char* pPathID) {
    (void)pFileName;
    (void)pPathID;
    auto* entry = new CursorEntry_t{};
    m_CursorEntries.push_back(entry);
    return static_cast<InputCursorHandle_t>(m_CursorEntries.size() - 1);
}

void CInputSystem::UnloadCursor(InputCursorHandle_t hCursor) {
    if (hCursor < m_CursorEntries.size() && m_CursorEntries[hCursor]) {
        delete m_CursorEntries[hCursor];
        m_CursorEntries[hCursor] = nullptr;
    }
}

void CInputSystem::SetCursorIcon(InputCursorHandle_t hCursor, bool bForce) {
    (void)bForce;
    m_hActiveCursor = hCursor;
}

void CInputSystem::EnableCursor(bool bEnable) {
    m_bCursorEnabled = bEnable;
}

bool CInputSystem::ScaleCursorEntry(CursorEntry_t* pEntry, const char* pName) {
    (void)pName;
    if (!pEntry || pEntry->m_nSurfaceCount <= 0) return false;
    pEntry->m_flLastScale = m_flCursorScale;
    return true;
}

void CInputSystem::SetCursorScale(float flScale) {
    m_flCursorScale = flScale;
    for (auto* entry : m_CursorEntries) {
        if (entry) {
            ScaleCursorEntry(entry, nullptr);
        }
    }
}

void CInputSystem::UpdateCursorScaleForWindow() {
    if (g_InputConVars.cl_auto_cursor_scale) {
        SetCursorScale(g_InputConVars.cl_cursor_scale);
    }
}

void CInputSystem::GetCursorPosition(float* x, float* y, PlatWindow_t hWnd) const {
    (void)hWnd;
    const auto& st = m_InputState[m_nActiveStateIndex];
    if (x) *x = st.m_flCursorX * m_flCoordScaleX + m_flCoordBiasX;
    if (y) *y = st.m_flCursorY * m_flCoordScaleY + m_flCoordBiasY;
}

void CInputSystem::SetCursorPosition(float x, float y, PlatWindow_t hWnd) {
    (void)hWnd;
    auto& st = m_InputState[m_nActiveStateIndex];
    st.m_flCursorX = (x - m_flCoordBiasX) / m_flCoordScaleX;
    st.m_flCursorY = (y - m_flCoordBiasY) / m_flCoordScaleY;
}

void CInputSystem::SetCursorCoordinateBias(PlatWindow_t hWnd, float bx, float by, float sx, float sy) {
    (void)hWnd;
    m_flCoordBiasX = bx;
    m_flCoordBiasY = by;
    m_flCoordScaleX = sx;
    m_flCoordScaleY = sy;
}

void CInputSystem::SpewCursorState() const {}

void CInputSystem::PollSDLJoysticks() {
    for (int i = 0; i < 4; ++i) {
        if (m_Joysticks[i].m_pJoystick) {
            DispatchJoystickButtonEvents(i);
        }
    }
}

void CInputSystem::DisconnectSDLJoystick(int32_t nInstanceId) {
    for (auto& slot : m_Joysticks) {
        if (slot.m_nInstanceId == nInstanceId) {
            slot = SDLJoystickSlot_t{};
            PostEvent(InputEventType_t::IE_ControllerUnplugged, 0, nInstanceId, 0, 0);
        }
    }
}

void CInputSystem::DispatchJoystickButtonEvents(int32_t nJoyIdx) {
    (void)nJoyIdx;
}

void CInputSystem::SetIMEEnabled(bool bEnable) {
    m_bIMEEnabled = bEnable;
}

void CInputSystem::SetTextInputRect(int x, int y, int w, int h) {
    (void)x; (void)y; (void)w; (void)h;
}

void CInputSystem::ResetTextInput() {}
void CInputSystem::InitIMEWindow() {}

void CInputSystem::InitScanCodeToButtonCodeTables() {}
void CInputSystem::InitUSKeyboardLayoutMapping() {}
void CInputSystem::InitSDLKeyCodeRBTree() {}
void CInputSystem::InitSDLScancodeTables() {}
void CInputSystem::BuildLocalizedButtonNames(bool bScancodeMode) { (void)bScancodeMode; }

// ---------------------------------------------------------------------------
// CInputStackSystem (0x1800017e0 - 0x1800027d0)
// ---------------------------------------------------------------------------

CInputStackSystem::~CInputStackSystem() {
    for (auto* ctx : m_ContextStack) {
        delete ctx;
    }
    m_ContextStack.clear();
}

bool CInputStackSystem::Connect(void* (*factory)(const char*, int*)) {
    (void)factory;
    return true;
}

bool CInputStackSystem::Init() {
    return true;
}

InputContext_t* CInputStackSystem::PushInputContext(const char* pName, uint32_t nFlags) {
    auto* ctx = new InputContext_t{};
    ctx->m_pName = pName;
    ctx->m_nFlags = nFlags;
    for (auto& h : ctx->m_hCursors) {
        h = INPUT_CURSOR_HANDLE_INVALID;
    }
    m_ContextStack.push_back(ctx);
    UpdateContextState(0xFFFFFFFFu);
    return ctx;
}

void CInputStackSystem::PopInputContext() {
    if (m_ContextStack.empty()) return;
    delete m_ContextStack.back();
    m_ContextStack.pop_back();
    UpdateContextState(0xFFFFFFFFu);
}

bool CInputStackSystem::RemoveInputContext(InputContext_t* pContext) {
    auto it = std::find(m_ContextStack.begin(), m_ContextStack.end(), pContext);
    if (it == m_ContextStack.end()) return false;
    delete *it;
    m_ContextStack.erase(it);
    UpdateContextState(0xFFFFFFFFu);
    return true;
}

bool CInputStackSystem::MoveContextAbove(InputContext_t* pContext, InputContext_t* pTarget) {
    auto itCtx = std::find(m_ContextStack.begin(), m_ContextStack.end(), pContext);
    auto itTgt = std::find(m_ContextStack.begin(), m_ContextStack.end(), pTarget);
    if (itCtx == m_ContextStack.end() || itTgt == m_ContextStack.end() || pContext == pTarget) return false;
    m_ContextStack.erase(itCtx);
    itTgt = std::find(m_ContextStack.begin(), m_ContextStack.end(), pTarget);
    m_ContextStack.insert(itTgt + 1, pContext);
    UpdateContextState(0xFFFFFFFFu);
    return true;
}

bool CInputStackSystem::MoveContextBelow(InputContext_t* pContext, InputContext_t* pTarget) {
    auto itCtx = std::find(m_ContextStack.begin(), m_ContextStack.end(), pContext);
    auto itTgt = std::find(m_ContextStack.begin(), m_ContextStack.end(), pTarget);
    if (itCtx == m_ContextStack.end() || itTgt == m_ContextStack.end() || pContext == pTarget) return false;
    m_ContextStack.erase(itCtx);
    itTgt = std::find(m_ContextStack.begin(), m_ContextStack.end(), pTarget);
    m_ContextStack.insert(itTgt, pContext);
    UpdateContextState(0xFFFFFFFFu);
    return true;
}

bool CInputStackSystem::IsTopmostEnabledContext(InputContext_t* pContext, uint32_t nFlags) const {
    for (auto it = m_ContextStack.rbegin(); it != m_ContextStack.rend(); ++it) {
        if ((*it)->m_bEnabled && ((*it)->m_nFlags & nFlags) == nFlags) {
            return *it == pContext;
        }
    }
    return false;
}

void CInputStackSystem::UpdateContextState(uint32_t nDirtyFlags) {
    (void)nDirtyFlags;
    if (!m_pInputSystem || m_ContextStack.empty()) return;
    InputContext_t* top = nullptr;
    for (auto it = m_ContextStack.rbegin(); it != m_ContextStack.rend(); ++it) {
        if ((*it)->m_bEnabled) {
            top = *it;
            break;
        }
    }
    if (!top) return;
    m_pInputSystem->EnableCursor(top->m_bCursorVisible);
    m_pInputSystem->SetRelativeMouseMode(top->m_bRelativeMouse);
    m_pInputSystem->EnableMouseCapture(top->m_bMouseCapture ? top->m_hCaptureWindow : nullptr);
    m_pInputSystem->SetCursorClip(top->m_hClipWindow);
    m_pInputSystem->SetIMEEnabled(top->m_bIMEEnabled);
}

void CInputStackSystem::SpewInputStack() const {}

} // namespace cs2::inputsystem
