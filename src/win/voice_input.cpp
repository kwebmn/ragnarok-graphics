#include "win/voice_input.hpp"

#include <windows.h>
#include <hstring.h>
#include <inspectable.h>

#include <string>
#include <vector>

#include "win/log.hpp"

namespace uagfx::win::voice {

// The WinRT interfaces called, declared by hand - outside the unnamed namespace on purpose: there GCC sees no
// class derived from them and turns each call into one of __cxa_pure_virtual (2.5.0-2.5.7's DRED crash;
// tools/check_pure_calls.py). Their slots from 6, after IInspectable's
struct IAsyncInfoV : IInspectable {  // Windows.Foundation.IAsyncInfo
    virtual HRESULT STDMETHODCALLTYPE get_Id(UINT32* id) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Status(int* status) = 0;  // 0 started, 1 completed, 2 cancelled, 3 error
    virtual HRESULT STDMETHODCALLTYPE get_ErrorCode(HRESULT* code) = 0;
    virtual HRESULT STDMETHODCALLTYPE Cancel() = 0;
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
};
struct IAsyncOperationV : IInspectable {  // IAsyncOperation<T*>: its handler unused - its state is polled
    virtual HRESULT STDMETHODCALLTYPE put_Completed(void* handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Completed(void** handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResults(IInspectable** result) = 0;
};
struct IClosableV : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
};
struct IVectorViewV : IInspectable {  // IVectorView<Language*>
    virtual HRESULT STDMETHODCALLTYPE GetAt(UINT32 index, IInspectable** item) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Size(UINT32* size) = 0;
};
struct ILanguageV : IInspectable {  // Windows.Globalization.ILanguage
    virtual HRESULT STDMETHODCALLTYPE get_LanguageTag(HSTRING* tag) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_DisplayName(HSTRING* name) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_NativeName(HSTRING* name) = 0;
};
struct ILanguageFactoryV : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE CreateLanguage(HSTRING tag, IInspectable** language) = 0;
};
struct IRecognizerTimeoutsV : IInspectable {  // TimeSpan: 100 ns ticks, passed as its one INT64
    virtual HRESULT STDMETHODCALLTYPE get_InitialSilenceTimeout(INT64* ticks) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_InitialSilenceTimeout(INT64 ticks) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_EndSilenceTimeout(INT64* ticks) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_EndSilenceTimeout(INT64 ticks) = 0;
};
struct IRecognizerV : IInspectable {  // ISpeechRecognizer
    virtual HRESULT STDMETHODCALLTYPE get_CurrentLanguage(IInspectable** language) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Constraints(IInspectable** constraints) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Timeouts(IInspectable** timeouts) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_UIOptions(IInspectable** options) = 0;
    virtual HRESULT STDMETHODCALLTYPE CompileConstraintsAsync(IAsyncOperationV** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE RecognizeAsync(IAsyncOperationV** operation) = 0;
};
struct IRecognizerFactoryV : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE Create(IInspectable* language, IInspectable** recognizer) = 0;
};
struct IRecognizerStaticsV : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_SystemSpeechLanguage(IInspectable** language) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_SupportedTopicLanguages(IVectorViewV** languages) = 0;
};
struct ICompilationResultV : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Status(int* status) = 0;
};
struct IRecognitionResultV : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Status(int* status) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Text(HSTRING* text) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Confidence(int* confidence) = 0;  // 0 high .. 3 rejected
};

namespace {

using voiceline::Problem;
using voiceline::State;

// WinRT's entry points from combase.dll (Windows 8 and later), found at run time: the driver's imports stay as they
// are, and Windows 7 is told «no speech here» instead of the game not starting
using RoInitializeFn = HRESULT(WINAPI*)(int);
using RoUninitializeFn = void(WINAPI*)();
using RoGetActivationFactoryFn = HRESULT(WINAPI*)(HSTRING, REFIID, void**);
using RoActivateInstanceFn = HRESULT(WINAPI*)(HSTRING, IInspectable**);
using CreateStringFn = HRESULT(WINAPI*)(const wchar_t*, UINT32, HSTRING*);
using DeleteStringFn = HRESULT(WINAPI*)(HSTRING);
using RawBufferFn = const wchar_t*(WINAPI*)(HSTRING, UINT32*);

struct Ro {
    RoInitializeFn init = nullptr;
    RoUninitializeFn uninit = nullptr;
    RoGetActivationFactoryFn factory = nullptr;
    RoActivateInstanceFn activate = nullptr;
    CreateStringFn createString = nullptr;
    DeleteStringFn deleteString = nullptr;
    RawBufferFn raw = nullptr;
};

template <typename Fn>
Fn proc(HMODULE m, const char* name) {
    return m ? reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(m, name))) : nullptr;
}

const Ro* ro() {
    static const Ro r = [] {
        const HMODULE m = LoadLibraryW(L"combase.dll");
        return Ro{proc<RoInitializeFn>(m, "RoInitialize"),
                  proc<RoUninitializeFn>(m, "RoUninitialize"),
                  proc<RoGetActivationFactoryFn>(m, "RoGetActivationFactory"),
                  proc<RoActivateInstanceFn>(m, "RoActivateInstance"),
                  proc<CreateStringFn>(m, "WindowsCreateString"),
                  proc<DeleteStringFn>(m, "WindowsDeleteString"),
                  proc<RawBufferFn>(m, "WindowsGetStringRawBuffer")};
    }();
    return r.init && r.uninit && r.factory && r.activate && r.createString && r.deleteString && r.raw ? &r : nullptr;
}

// The interfaces asked for, as far as they are called (their ids and order: Windows' metadata, as Wine's
// include/windows.media.speechrecognition.idl and windows.globalization.idl list them; slots from 6, after
// IInspectable's). A runtime class's object is its default interface: SpeechRecognitionResult* is the result's
const GUID kIidAsyncInfo = {0x00000036, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
const GUID kIidClosable = {0x30d5a829, 0x7fa4, 0x4026, {0x83, 0xbb, 0xd7, 0x5b, 0xae, 0x4e, 0xa9, 0x9e}};
const GUID kIidLanguage = {0xea79a752, 0xf7c2, 0x4265, {0xb1, 0xbd, 0xc4, 0xde, 0xc4, 0xe4, 0xf0, 0x80}};
const GUID kIidLanguageFactory = {0x9b0252ac, 0x0c27, 0x44f8, {0xb7, 0x92, 0x97, 0x93, 0xfb, 0x66, 0xc6, 0x3e}};
const GUID kIidRecognizer = {0x0bc3c9cb, 0xc26a, 0x40f2, {0xae, 0xb5, 0x80, 0x96, 0xb2, 0xe4, 0x80, 0x73}};
const GUID kIidRecognizerFactory = {0x60c488dd, 0x7fb8, 0x4033, {0xac, 0x70, 0xd0, 0x46, 0xf6, 0x48, 0x18, 0xe1}};
const GUID kIidRecognizerStatics = {0x87a35eac, 0xa7dc, 0x4b0b, {0xbc, 0xc9, 0x24, 0xf4, 0x7c, 0x0b, 0x7e, 0xbf}};
const GUID kIidTimeouts = {0x2ef76fca, 0x6a3c, 0x4dca, {0xa1, 0x53, 0xdf, 0x1b, 0xc8, 0x8a, 0x79, 0xaf}};
const GUID kIidCompilationResult = {0x407e6c5d, 0x6ac7, 0x4da4, {0x9c, 0xc1, 0x2f, 0xce, 0x32, 0xcf, 0x74, 0x89}};
const GUID kIidRecognitionResult = {0x4e303157, 0x034e, 0x4652, {0x85, 0x7e, 0xd0, 0x45, 0x4c, 0xc4, 0xbe, 0xec}};

// An interface held: released when it goes
template <typename T>
struct Ref {
    T* p = nullptr;
    Ref() = default;
    Ref(const Ref&) = delete;
    Ref& operator=(const Ref&) = delete;
    ~Ref() {
        if (p) p->Release();
    }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
    void** out() { return reinterpret_cast<void**>(&p); }
};

template <typename T>
HRESULT ask(IUnknown* from, const GUID& iid, Ref<T>& to) {
    return from ? from->QueryInterface(iid, to.out()) : E_POINTER;
}

// A string of WinRT's for the call's time
struct HString {
    const Ro& r;
    HSTRING h = nullptr;
    HString(const Ro& runtime, const wchar_t* s) : r(runtime) { r.createString(s, UINT32(lstrlenW(s)), &h); }
    ~HString() {
        if (h) r.deleteString(h);
    }
};

std::string narrow(const Ro& r, HSTRING h) {
    UINT32 n = 0;
    const wchar_t* w = h ? r.raw(h, &n) : nullptr;
    std::string s;
    if (w && n > 0) {
        const int bytes = WideCharToMultiByte(CP_UTF8, 0, w, int(n), nullptr, 0, nullptr, nullptr);
        if (bytes > 0) {
            s.resize(size_t(bytes));
            WideCharToMultiByte(CP_UTF8, 0, w, int(n), &s[0], bytes, nullptr, nullptr);
        }
    }
    if (h) r.deleteString(h);
    return s;
}

std::wstring widen(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n > 0 ? n : 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), &w[0], n);
    return w;
}

// A language's tag and its own name («ru-RU», «русский»)
void describe(const Ro& r, IInspectable* language, std::string& tag, std::string& name) {
    Ref<ILanguageV> l;
    if (FAILED(ask(language, kIidLanguage, l))) return;
    HSTRING h = nullptr;
    if (SUCCEEDED(l->get_LanguageTag(&h))) tag = narrow(r, h);
    h = nullptr;
    if (SUCCEEDED(l->get_NativeName(&h))) name = narrow(r, h);
}

// A language's own name by its tag («русский» for «ru-RU»): Windows knows it even without its speech
std::string nameOf(const Ro& r, const std::string& tag) {
    Ref<ILanguageFactoryV> lf;
    Ref<IInspectable> language;
    {
        HString cls(r, L"Windows.Globalization.Language");
        if (FAILED(r.factory(cls.h, kIidLanguageFactory, lf.out())) || !lf) return {};
    }
    const std::wstring w = widen(tag);
    HString t(r, w.c_str());
    if (FAILED(lf->CreateLanguage(t.h, &language.p)) || !language) return {};
    std::string got, name;
    describe(r, language.p, got, name);
    return name;
}

// What the game's thread reads, and the generation of the start that may write it (a newer start, or a stop, makes
// the older thread's words void and stops it)
struct Shared {
    CRITICAL_SECTION lock;
    volatile LONG generation = 0;
    State state = State::Off;
    Problem problem = Problem::None;
    uint32_t code = 0;
    std::string name, asked;
    std::vector<std::string> phrases;
    Shared() { InitializeCriticalSection(&lock); }
};

Shared& shared() {
    static Shared* s = new Shared();  // never freed: a thread may still be finishing at the game's exit
    return *s;
}

struct Lock {
    Shared& s;
    explicit Lock(Shared& sh) : s(sh) { EnterCriticalSection(&s.lock); }
    ~Lock() { LeaveCriticalSection(&s.lock); }
};

struct Job {
    LONG generation = 0;
    std::string language;
    bool probe = false;  // made and asked for, then stopped
};

bool current(const Job& j) { return InterlockedCompareExchange(&shared().generation, 0, 0) == j.generation; }

void setState(const Job& j, State st) {
    Shared& s = shared();
    Lock l(s);
    if (s.generation == j.generation) s.state = st;
}

void fail(const Job& j, Problem p, uint32_t code, const char* what) {
    Shared& s = shared();
    {
        Lock l(s);
        if (s.generation != j.generation) return;
        s.state = State::Failed;
        s.problem = p;
        s.code = code;
    }
    LOG_INFO("voice: stopped - %s (0x%08X, problem %d)", what, unsigned(code), int(p));
}

// An operation waited for by its state: true completed; false cancelled (a stop) or failed (`error` its code)
bool wait(const Job& j, IAsyncOperationV* op, HRESULT& error) {
    error = S_OK;
    Ref<IAsyncInfoV> info;
    if (FAILED(ask(op, kIidAsyncInfo, info))) {
        error = E_NOINTERFACE;
        return false;
    }
    bool cancelled = false;
    for (int waited = 0;; waited += 20) {
        int status = 0;
        if (FAILED(info->get_Status(&status))) {
            error = E_FAIL;
            return false;
        }
        if (status == 1) return true;
        if (status == 3) {
            info->get_ErrorCode(&error);
            return false;
        }
        if (status == 2) return false;
        if (!cancelled && !current(j)) {
            info->Cancel();
            cancelled = true;
            waited = 0;
        }
        if (cancelled && waited > 3000) return false;  // never settled: left to Windows
        Sleep(20);
    }
}

void listen(const Ro& r, Job& j) {
    // what this Windows takes down, logged: the players' logs tell which languages they have
    Ref<IRecognizerStaticsV> statics;
    HRESULT hr;
    {
        HString cls(r, L"Windows.Media.SpeechRecognition.SpeechRecognizer");
        hr = r.factory(cls.h, kIidRecognizerStatics, statics.out());
    }
    if (FAILED(hr) || !statics) {
        fail(j, Problem::NoSpeech, uint32_t(hr), "no speech recogniser in this Windows");
        return;
    }
    std::string ownTag, ownName;
    HRESULT hrOwn, hrList;  // 3.0.26-beta.15: Windows' answers logged too
    {
        Ref<IInspectable> own;
        hrOwn = statics->get_SystemSpeechLanguage(&own.p);
        if (SUCCEEDED(hrOwn) && own) describe(r, own.p, ownTag, ownName);
    }
    std::vector<std::string> offered;
    std::string list;
    {
        Ref<IVectorViewV> view;
        UINT32 n = 0;
        hrList = statics->get_SupportedTopicLanguages(&view.p);
        if (SUCCEEDED(hrList) && view && SUCCEEDED(view->get_Size(&n)))
            for (UINT32 i = 0; i < n && i < 64; ++i) {
                Ref<IInspectable> l;
                std::string tag, name;
                if (SUCCEEDED(view->GetAt(i, &l.p)) && l) describe(r, l.p, tag, name);
                if (tag.empty()) continue;
                offered.push_back(tag);
                list += (list.empty() ? "" : ", ") + tag;
            }
    }
    LOG_INFO("voice: Windows takes speech down in %s (0x%08X); its own speech language %s (%s) (0x%08X)",
             list.empty() ? "no language" : list.c_str(), unsigned(hrList), ownTag.empty() ? "-" : ownTag.c_str(),
             ownName.c_str(), unsigned(hrOwn));
    if (voiceline::noSpeechLanguage(offered, ownTag)) {  // 3.0.26-beta.15: the owner's PC 13.12 - 0x80070490 next
        fail(j, Problem::NoLanguage, 0, "Windows has no speech language installed (its Settings - Speech)");
        return;
    }
    bool missing = false;
    const std::string tag = voiceline::chooseLanguage(j.language, offered, missing);
    bool ownMissing = false;  // Windows' own speech language, when none was asked: one it takes down?
    if (j.language.empty() && !ownTag.empty() && !offered.empty())
        voiceline::chooseLanguage(ownTag, offered, ownMissing);
    if (missing || ownMissing) {  // the bar names it: «русский»
        const std::string name = ownMissing ? ownName : nameOf(r, j.language);
        {
            Shared& s = shared();
            Lock l(s);
            if (s.generation == j.generation) s.name = name.empty() ? (ownMissing ? ownTag : j.language) : name;
        }
        fail(j, Problem::Language, 0, ownMissing ? "Windows' own speech language has no dictation"
                                                 : "the language asked has no dictation here");
        return;
    }

    // the recogniser, in the language chosen (or Windows' own)
    Ref<IRecognizerV> rec;
    if (!tag.empty()) {
        Ref<ILanguageFactoryV> lf;
        Ref<IRecognizerFactoryV> rf;
        Ref<IInspectable> language, made;
        {
            HString cls(r, L"Windows.Globalization.Language");
            hr = r.factory(cls.h, kIidLanguageFactory, lf.out());
        }
        if (SUCCEEDED(hr)) {
            const std::wstring w = widen(tag);
            HString t(r, w.c_str());
            hr = lf->CreateLanguage(t.h, &language.p);
        }
        if (SUCCEEDED(hr)) {
            HString cls(r, L"Windows.Media.SpeechRecognition.SpeechRecognizer");
            hr = r.factory(cls.h, kIidRecognizerFactory, rf.out());
        }
        if (SUCCEEDED(hr)) hr = rf->Create(language.p, &made.p);
        if (SUCCEEDED(hr)) hr = ask(made.p, kIidRecognizer, rec);
    } else {
        Ref<IInspectable> made;
        HString cls(r, L"Windows.Media.SpeechRecognition.SpeechRecognizer");
        hr = r.activate(cls.h, &made.p);
        if (SUCCEEDED(hr)) hr = ask(made.p, kIidRecognizer, rec);
    }
    if (FAILED(hr) || !rec) {
        fail(j, voiceline::problemOfCode(uint32_t(hr)), uint32_t(hr), "the recogniser not made");
        return;
    }
    struct Closed {  // its microphone let go at once, whichever way the listening ends (then released)
        IInspectable* p;
        ~Closed() {
            Ref<IClosableV> c;
            if (SUCCEEDED(ask(p, kIidClosable, c))) c->Close();
        }
    } closed{rec.p};
    {
        Ref<IInspectable> l;
        std::string t, name;
        if (SUCCEEDED(rec->get_CurrentLanguage(&l.p)) && l) describe(r, l.p, t, name);
        Shared& s = shared();
        Lock lk(s);
        if (s.generation == j.generation) s.name = name.empty() ? t : name;
        LOG_INFO("voice: the recogniser made - it listens in %s (%s)", t.c_str(), name.c_str());
    }
    {  // a phrase ends at a pause of 1 s; 15 s of silence end a listening (the next one begins at once)
        Ref<IInspectable> t;
        Ref<IRecognizerTimeoutsV> timeouts;
        if (SUCCEEDED(rec->get_Timeouts(&t.p)) && SUCCEEDED(ask(t.p, kIidTimeouts, timeouts))) {
            timeouts->put_EndSilenceTimeout(10000000LL);
            timeouts->put_InitialSilenceTimeout(150000000LL);
        }
    }
    // the dictation (no constraints: Windows' own, online) - here Windows says whether it allows it
    {
        Ref<IAsyncOperationV> op;
        hr = rec->CompileConstraintsAsync(&op.p);
        HRESULT error = S_OK;
        if (FAILED(hr) || !op || !wait(j, op.p, error)) {
            if (current(j))
                fail(j, voiceline::problemOfCode(uint32_t(FAILED(hr) ? hr : error)), uint32_t(FAILED(hr) ? hr : error),
                     "the dictation not prepared");
            return;
        }
        Ref<IInspectable> got;
        Ref<ICompilationResultV> compiled;
        int status = -1;
        if (FAILED(op->GetResults(&got.p)) || FAILED(ask(got.p, kIidCompilationResult, compiled)) ||
            FAILED(compiled->get_Status(&status)) || status != 0) {
            const Problem p = voiceline::problemOfStatus(status);
            fail(j, p == Problem::None ? Problem::Other : p, uint32_t(status), "the dictation not allowed");
            return;
        }
    }
    if (j.probe) {
        setState(j, State::Off);
        LOG_INFO("voice: probe - the dictation allowed; nothing listened to");
        return;
    }
    setState(j, State::Listening);
    LOG_INFO("voice: listening");
    int idle = 0;  // listenings in a row that ended at once with nothing (a broken input): stopped at 20
    int silences = 0, results = 0;  // the log's lines: the first silences and the first results
    while (current(j)) {
        const ULONGLONG began = GetTickCount64();
        Ref<IAsyncOperationV> op;
        hr = rec->RecognizeAsync(&op.p);
        HRESULT error = S_OK;
        if (FAILED(hr) || !op || !wait(j, op.p, error)) {
            if (current(j))
                fail(j, voiceline::problemOfCode(uint32_t(FAILED(hr) ? hr : error)), uint32_t(FAILED(hr) ? hr : error),
                     "a listening failed");
            return;
        }
        Ref<IInspectable> got;
        Ref<IRecognitionResultV> result;
        int status = -1;
        if (FAILED(op->GetResults(&got.p)) || FAILED(ask(got.p, kIidRecognitionResult, result)) ||
            FAILED(result->get_Status(&status))) {
            fail(j, Problem::Other, uint32_t(status), "a listening's result not read");
            return;
        }
        const Problem p = voiceline::problemOfStatus(status);
        if (p != Problem::None) {
            fail(j, p, uint32_t(status), "a listening ended with a problem");
            return;
        }
        std::string text;
        int confidence = 3;
        if (status == 0) {
            HSTRING h = nullptr;
            result->get_Confidence(&confidence);
            if (SUCCEEDED(result->get_Text(&h))) text = narrow(r, h);
        }
        const ULONGLONG took = GetTickCount64() - began;
        // the words themselves never logged (a player's speech); their length and how sure Windows was - the first
        // 30 of them, and silence (status 7, every 15 s) the first 3 times
        if (status == 7 ? silences++ < 3 : results++ < 30)
            LOG_INFO("voice: a listening ended - status %d, %u bytes heard, confidence %d, %u ms", status,
                     unsigned(text.size()), confidence, unsigned(took));
        if (!text.empty() && confidence < 3) {
            idle = 0;
            Shared& s = shared();
            Lock l(s);
            if (s.generation == j.generation && s.phrases.size() < 16) s.phrases.push_back(text);
        } else if (took < 300 && ++idle >= 20) {
            fail(j, Problem::Other, uint32_t(status), "the listenings end at once with nothing");
            return;
        }
    }
}

DWORD WINAPI work(void* p) {
    Job* j = static_cast<Job*>(p);
    const Ro* r = ro();
    if (!r) {
        fail(*j, Problem::NoSpeech, 0, "no WinRT in this Windows (combase.dll)");
    } else {
        const HRESULT hr = r->init(1);  // RO_INIT_MULTITHREADED: a thread of its own, no window
        listen(*r, *j);
        if (SUCCEEDED(hr)) r->uninit();
    }
    {
        Shared& s = shared();
        Lock l(s);
        if (s.generation == j->generation && s.state != State::Failed) s.state = State::Off;
    }
    delete j;
    return 0;
}

void begin(const std::string& language, bool probe) {
    Shared& s = shared();
    Job* j = new Job();
    j->language = language;
    j->probe = probe;
    {
        Lock l(s);
        j->generation = InterlockedIncrement(&s.generation);
        s.state = State::Starting;
        s.problem = Problem::None;
        s.code = 0;
        s.name.clear();
        s.asked = language;
        s.phrases.clear();
    }
    const HANDLE t = CreateThread(nullptr, 0, work, j, 0, nullptr);
    if (t) {
        CloseHandle(t);
        LOG_INFO("voice: %s (%s)", probe ? "probing" : "starting",
                 language.empty() ? "Windows' own speech language" : language.c_str());
    } else {
        fail(*j, Problem::Other, uint32_t(GetLastError()), "no thread for it");
        delete j;
    }
}

}  // namespace

void start(const std::string& language) { begin(language, false); }

void probe(const std::string& language) { begin(language, true); }

void stop() {
    Shared& s = shared();
    Lock l(s);
    InterlockedIncrement(&s.generation);
    if (s.state != State::Off) LOG_INFO("voice: stopped by the microphone's button (or the game behind)");
    s.state = State::Off;
    s.problem = Problem::None;
    s.phrases.clear();
}

State state() {
    Shared& s = shared();
    Lock l(s);
    return s.state;
}

Problem problem() {
    Shared& s = shared();
    Lock l(s);
    return s.problem;
}

uint32_t problemCode() {
    Shared& s = shared();
    Lock l(s);
    return s.code;
}

std::string languageName() {
    Shared& s = shared();
    Lock l(s);
    return s.name;
}

std::string languageAsked() {
    Shared& s = shared();
    Lock l(s);
    return s.asked;
}

std::vector<std::string> takePhrases() {
    Shared& s = shared();
    Lock l(s);
    std::vector<std::string> out;
    out.swap(s.phrases);
    return out;
}

}  // namespace uagfx::win::voice
