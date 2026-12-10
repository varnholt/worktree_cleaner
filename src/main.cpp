#include <windows.h>

#include <d3d11.h>

#include <filesystem>
#include <string>

#include "applicationinfo.h"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "mainwindow.h"
#include "pathutils.h"
#include "uilayout.h"
#include "uistyle.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND window, UINT message, WPARAM w_param, LPARAM l_param);

namespace
{
constexpr auto window_width = 1500;
constexpr auto window_height = 900;
constexpr auto minimum_window_width = 960;
constexpr auto minimum_window_height = 600;
constexpr auto default_dpi = 96.0f;
constexpr float clear_color[4] = {0.1f, 0.1f, 0.12f, 1.0f};

struct Graphics
{
   ID3D11Device* _device = nullptr;
   ID3D11DeviceContext* _context = nullptr;
   IDXGISwapChain* _swap_chain = nullptr;
   ID3D11RenderTargetView* _render_target = nullptr;
   UINT _resize_width = 0;
   UINT _resize_height = 0;
};

Graphics graphics;

// the window procedure is a plain function, so the state it changes lives here
float window_dpi_scale = 1.0f;
UiLayout* zoom_target = nullptr;

void createRenderTarget()
{
   ID3D11Texture2D* back_buffer = nullptr;
   graphics._swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
   graphics._device->CreateRenderTargetView(back_buffer, nullptr, &graphics._render_target);
   back_buffer->Release();
}

void releaseRenderTarget()
{
   if (graphics._render_target != nullptr)
   {
      graphics._render_target->Release();
      graphics._render_target = nullptr;
   }
}

bool createDevice(HWND window)
{
   DXGI_SWAP_CHAIN_DESC description{};
   description.BufferCount = 2;
   description.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
   description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
   description.OutputWindow = window;
   description.SampleDesc.Count = 1;
   description.Windowed = TRUE;
   description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

   const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
   D3D_FEATURE_LEVEL level{};
   auto result = D3D11CreateDeviceAndSwapChain(
      nullptr,
      D3D_DRIVER_TYPE_HARDWARE,
      nullptr,
      0,
      levels,
      2,
      D3D11_SDK_VERSION,
      &description,
      &graphics._swap_chain,
      &graphics._device,
      &level,
      &graphics._context
   );

   // machines without a usable GPU driver, such as remote sessions, fall back to the software rasterizer
   if (result == DXGI_ERROR_UNSUPPORTED)
   {
      result = D3D11CreateDeviceAndSwapChain(
         nullptr,
         D3D_DRIVER_TYPE_WARP,
         nullptr,
         0,
         levels,
         2,
         D3D11_SDK_VERSION,
         &description,
         &graphics._swap_chain,
         &graphics._device,
         &level,
         &graphics._context
      );
   }

   if (FAILED(result))
   {
      return false;
   }

   createRenderTarget();
   return true;
}

void releaseDevice()
{
   releaseRenderTarget();
   for (IUnknown* object :
        {static_cast<IUnknown*>(graphics._swap_chain), static_cast<IUnknown*>(graphics._context), static_cast<IUnknown*>(graphics._device)})
   {
      if (object != nullptr)
      {
         object->Release();
      }
   }
}

LRESULT WINAPI handleWindowMessage(HWND window, UINT message, WPARAM w_param, LPARAM l_param)
{
   // Ctrl + wheel zooms the text; ImGui must not see it, or the list under the mouse scrolls as well
   if ((message == WM_MOUSEWHEEL) && ((GET_KEYSTATE_WPARAM(w_param) & MK_CONTROL) != 0) && (zoom_target != nullptr))
   {
      zoom_target->zoomBy((GET_WHEEL_DELTA_WPARAM(w_param) > 0) ? 1 : -1);
      return 0;
   }

   if (ImGui_ImplWin32_WndProcHandler(window, message, w_param, l_param))
   {
      return TRUE;
   }

   switch (message)
   {
      case WM_SIZE:
         if (w_param != SIZE_MINIMIZED)
         {
            graphics._resize_width = LOWORD(l_param);
            graphics._resize_height = HIWORD(l_param);
         }
         return 0;
      case WM_SYSCOMMAND:
         // the Alt key would otherwise open the window menu
         if ((w_param & 0xfff0) == SC_KEYMENU)
         {
            return 0;
         }
         break;
      case WM_DPICHANGED:
      {
         window_dpi_scale = static_cast<float>(HIWORD(w_param)) / default_dpi;
         const auto* suggested = reinterpret_cast<const RECT*>(l_param);
         SetWindowPos(
            window,
            nullptr,
            suggested->left,
            suggested->top,
            suggested->right - suggested->left,
            suggested->bottom - suggested->top,
            SWP_NOZORDER | SWP_NOACTIVATE
         );
         return 0;
      }
      case WM_GETMINMAXINFO:
      {
         auto* limits = reinterpret_cast<MINMAXINFO*>(l_param);
         limits->ptMinTrackSize.x = static_cast<LONG>(minimum_window_width * window_dpi_scale);
         limits->ptMinTrackSize.y = static_cast<LONG>(minimum_window_height * window_dpi_scale);
         return 0;
      }
      case WM_DESTROY:
         PostQuitMessage(0);
         return 0;
   }

   return DefWindowProcW(window, message, w_param, l_param);
}

/// \brief the settings file in the user's local application data, so it does not depend on where the program starts.
std::string settingsFilePath()
{
   wchar_t buffer[MAX_PATH] = {};
   const auto length = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, MAX_PATH);
   if ((length == 0) || (length >= MAX_PATH))
   {
      return "imgui.ini";
   }

   const auto folder = std::filesystem::path{buffer} / ApplicationInfo::identifier;
   std::error_code error;
   std::filesystem::create_directories(folder, error);
   return PathUtils::toUtf8(folder / L"layout.ini");
}

void setUpImGui(HWND window, UiLayout& layout, CleanupSettings& cleanup_settings)
{
   IMGUI_CHECKVERSION();
   ImGui::CreateContext();
   auto& io = ImGui::GetIO();
   io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

   static const auto settings_file = settingsFilePath();
   io.IniFilename = settings_file.c_str();
   registerLayoutSettings(layout, cleanup_settings);

   ImGui_ImplWin32_Init(window);
   ImGui_ImplDX11_Init(graphics._device, graphics._context);
}

/// \brief rebuilds fonts and style when the monitor's scale or the zoom changed since the last frame.
void applyScaleIfChanged(const UiLayout& layout, float& applied_scale)
{
   const auto scale = window_dpi_scale * layout._zoom;
   if (scale == applied_scale)
   {
      return;
   }

   UiStyle::applyScale(scale);
   ImGui_ImplDX11_InvalidateDeviceObjects();  // the next frame uploads the new font texture
   applied_scale = scale;
}

void renderFrame()
{
   ImGui::Render();
   graphics._context->OMSetRenderTargets(1, &graphics._render_target, nullptr);
   graphics._context->ClearRenderTargetView(graphics._render_target, clear_color);
   ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
   graphics._swap_chain->Present(1, 0);
}

void applyPendingResize()
{
   if ((graphics._resize_width == 0) || (graphics._resize_height == 0))
   {
      return;
   }

   releaseRenderTarget();
   graphics._swap_chain->ResizeBuffers(0, graphics._resize_width, graphics._resize_height, DXGI_FORMAT_UNKNOWN, 0);
   graphics._resize_width = 0;
   graphics._resize_height = 0;
   createRenderTarget();
}
}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
   // git status must not take index locks while agents work in the same worktrees
   SetEnvironmentVariableW(L"GIT_OPTIONAL_LOCKS", L"0");
   SetEnvironmentVariableW(L"GIT_TERMINAL_PROMPT", L"0");

   ImGui_ImplWin32_EnableDpiAwareness();
   const auto dpi_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY));
   window_dpi_scale = dpi_scale;

   WNDCLASSEXW window_class{
      sizeof(window_class),
      CS_CLASSDC,
      handleWindowMessage,
      0,
      0,
      instance,
      nullptr,
      nullptr,
      nullptr,
      nullptr,
      ApplicationInfo::identifier,
      nullptr
   };
   RegisterClassExW(&window_class);
   const auto width = static_cast<int>(window_width * dpi_scale);
   const auto height = static_cast<int>(window_height * dpi_scale);
   const auto window = CreateWindowW(
      window_class.lpszClassName,
      ApplicationInfo::wide_display_name,
      WS_OVERLAPPEDWINDOW,
      CW_USEDEFAULT,
      CW_USEDEFAULT,
      width,
      height,
      nullptr,
      nullptr,
      instance,
      nullptr
   );

   if (!createDevice(window))
   {
      releaseDevice();
      UnregisterClassW(window_class.lpszClassName, instance);
      return 1;
   }

   // the window may open on another monitor than the primary one
   window_dpi_scale = ImGui_ImplWin32_GetDpiScaleForHwnd(window);
   ShowWindow(window, SW_SHOWDEFAULT);
   UpdateWindow(window);

   UiLayout layout;
   CleanupSettings cleanup_settings;
   setUpImGui(window, layout, cleanup_settings);
   zoom_target = &layout;
   auto applied_scale = 0.0f;

   {
      MainWindow main_window{layout, cleanup_settings};
      auto running = true;
      while (running)
      {
         MSG message;
         while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
         {
            TranslateMessage(&message);
            DispatchMessageW(&message);
            running = running && (message.message != WM_QUIT);
         }

         if (!running)
         {
            break;
         }

         applyPendingResize();
         applyScaleIfChanged(layout, applied_scale);
         ImGui_ImplDX11_NewFrame();
         ImGui_ImplWin32_NewFrame();
         ImGui::NewFrame();
         main_window.draw();
         renderFrame();
      }
   }

   zoom_target = nullptr;
   ImGui_ImplDX11_Shutdown();
   ImGui_ImplWin32_Shutdown();
   ImGui::DestroyContext();
   releaseDevice();
   DestroyWindow(window);
   UnregisterClassW(window_class.lpszClassName, instance);
   return 0;
}
