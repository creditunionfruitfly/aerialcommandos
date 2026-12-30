#pragma once
// Private to player.cpp. The engine owns the window, input loop and sounds.
// Media Foundation gets a child video surface inside the game's existing HWND.
// The Direct3D HUD remains visible in the two bars for captions and skip progress.
#include <windows.h>
#include <mfapi.h>
#include <mfmediaengine.h>
#include <shlwapi.h>
#include <atomic>
#include <bit>
#include <filesystem>
#include <vector>
// The Windows SDK defines all three as legacy RPC macros.
#undef near
#undef far
#undef small
#include "ui/layout.hpp"
#include "film/framing.hpp"

namespace film {
class Native {
    struct Events final : IMFMediaEngineNotify {
        std::atomic<ULONG> references{1};
        std::atomic<bool> failed{},ended{};
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override {
            if(!out)return E_POINTER;
            *out=nullptr;
            if(iid!=__uuidof(IUnknown)&&iid!=__uuidof(IMFMediaEngineNotify))return E_NOINTERFACE;
            *out=static_cast<IMFMediaEngineNotify*>(this);
            AddRef();
            return S_OK;
        }
        ULONG STDMETHODCALLTYPE AddRef() override {return ++references;}
        ULONG STDMETHODCALLTYPE Release() override {
            const ULONG n=--references;
            if(!n)delete this;
            return n;
        }
        HRESULT STDMETHODCALLTYPE EventNotify(DWORD code,DWORD_PTR handle,DWORD) override {
            if(code==MF_MEDIA_ENGINE_EVENT_ERROR)failed.store(true);
            if(code==MF_MEDIA_ENGINE_EVENT_ENDED)ended.store(true);
            if(code==MF_MEDIA_ENGINE_EVENT_NOTIFYSTABLESTATE&&handle)
                SetEvent(reinterpret_cast<HANDLE>(handle));
            return S_OK;
        }
    };
    template<class T> struct Ref {
        T* value{};
        ~Ref(){if(value)value->Release();}
        T* operator->()const {return value;}
    };
    HWND parent{},surface{};
    LONG oldW{},oldH{};
    HMODULE media{};
    Events* events{};
    IMFMediaEngine* movie{};
    decltype(&MFShutdown) shutdown{};
    bool com{},started{};

    template<class F> F symbol(const char* name) const {
        return std::bit_cast<F>(GetProcAddress(media,name));
    }
    bool resize() {
        RECT box{};
        if(!GetClientRect(parent,&box))return false;
        if(box.right<=0||box.bottom<=0)return true;
        if(box.right==oldW&&box.bottom==oldH)return true;
        ui::Layout layout;
        layout.fit(unsigned(box.right),unsigned(box.bottom));
        const auto frame=framing(layout.w,layout.h,true);
        const auto h=LONG(frame.height*layout.scale);
        const auto w=LONG(frame.width*layout.scale);
        if(w<1||h<1)return true;
        if(!SetWindowPos(surface,HWND_TOP,(box.right-w)/2,(box.bottom-h)/2,w,h,
                         SWP_NOACTIVATE|SWP_SHOWWINDOW))return false;
        if(movie) {
            Ref<IMFMediaEngineEx> video;
            if(SUCCEEDED(movie->QueryInterface(IID_PPV_ARGS(&video.value)))) {
                const RECT destination{0,0,w,h};
                (void)video->UpdateVideoStream(nullptr,&destination,nullptr);
            }
        }
        oldW=box.right; oldH=box.bottom;
        return true;
    }
  public:
    Native()=default;
    Native(const Native&)=delete;
    Native& operator=(const Native&)=delete;
    ~Native() {
        if(movie) {
            (void)movie->Shutdown();
            movie->Release();
        }
        if(events)events->Release();
        if(surface)DestroyWindow(surface);
        if(started)(void)shutdown();
        if(media)FreeLibrary(media);
        if(com)CoUninitialize();
    }
    bool play(void* host,const std::filesystem::path& folder,float volume,bool,Feature selection) {
        parent=static_cast<HWND>(host);
        if(!parent)return false;
        // Optional at load time, including on Windows installations without the media feature pack.
        media=LoadLibraryExW(L"mfplat.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!media)return false;
        auto startup=symbol<decltype(&MFStartup)>("MFStartup");
        auto attributes=symbol<decltype(&MFCreateAttributes)>("MFCreateAttributes");
        shutdown=symbol<decltype(shutdown)>("MFShutdown");
        if(!startup||!shutdown||!attributes)return false;
        const auto result=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        com=SUCCEEDED(result);
        if(!com&&result!=RPC_E_CHANGED_MODE)return false;
        if(FAILED(startup(MF_VERSION,MFSTARTUP_FULL)))return false;
        started=true;
        surface=CreateWindowExW(WS_EX_NOACTIVATE,L"STATIC",L"",WS_CHILD|WS_DISABLED|SS_BLACKRECT,
                                0,0,1,1,parent,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!surface||!resize())return false;
        Ref<IMFMediaEngineClassFactory> factory;
        Ref<IMFAttributes> attr;
        events=new Events;
        if(FAILED(CoCreateInstance(CLSID_MFMediaEngineClassFactory,nullptr,CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&factory.value))) ||
           FAILED(attributes(&attr.value,2)) ||
           FAILED(attr->SetUnknown(MF_MEDIA_ENGINE_CALLBACK,events)) ||
           FAILED(attr->SetUINT64(MF_MEDIA_ENGINE_PLAYBACK_HWND,reinterpret_cast<UINT_PTR>(surface))) ||
           FAILED(factory->CreateInstance(0,attr.value,&movie)))return false;
        std::error_code error;
        const auto basename=selection==Feature::keys?L"meanwhile-in-the-keys.mp4":L"bath-times-over.mp4";
        const auto file=std::filesystem::absolute(folder/basename,error);
        if(error)return false;
        std::vector<wchar_t> address(file.native().size()*3+MAX_PATH);
        auto length=DWORD(address.size());
        if(FAILED(UrlCreateFromPathW(file.c_str(),address.data(),&length,0)))return false;
        BSTR uri=SysAllocString(address.data());
        if(!uri)return false;
        const auto source=movie->SetSource(uri);
        SysFreeString(uri);
        if(FAILED(source)||FAILED(movie->SetVolume(volume)))return false;
        return SUCCEEDED(movie->Play());
    }
    double time(float) {
        if(events->failed.load()||!resize())return -1;
        if(events->ended.load()||movie->IsEnded())return -2;
        const double seconds=movie->GetCurrentTime();
        return std::isfinite(seconds)?seconds:0;
    }
};
} // namespace film
