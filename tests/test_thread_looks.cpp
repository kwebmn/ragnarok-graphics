#include <string>
#include <vector>

#include "core/thread_looks.hpp"
#include "test.hpp"

using namespace uagfx;
using threadlooks::Call;

// 3.0.27-beta.71 (F174)
TEST(thread_looks_what_was_asked_of_windows_and_by_whom) {
    const Call wait{"ntdll.dll", "NtWaitForSingleObject"}, waitEx{"KERNELBASE.dll", "WaitForSingleObjectEx"};
    const Call trust{"wintrust.dll", "WinVerifyTrust"}, streamline{"sl.interposer.dll", "slInit"};
    const Call ours{"uaro-render64.exe", ""}, driver{"nvwgf2umx.dll", ""}, ngx{"_nvngx.dll", ""};
    // the last of Windows' functions before NVIDIA's or ours, and theirs that asked; one more of theirs behind it
    CHECK_EQ(threadlooks::asked({wait, waitEx, trust, streamline}),
             std::string("WinVerifyTrust from sl.interposer.dll"));
    CHECK_EQ(threadlooks::asked({wait, waitEx, trust, streamline, streamline, ours}),
             std::string("WinVerifyTrust from sl.interposer.dll < uaro-render64.exe"));
    CHECK_EQ(threadlooks::asked({wait, driver, {"D3D12Core.dll", ""}, ngx, streamline}),
             std::string("NtWaitForSingleObject from nvwgf2umx.dll < _nvngx.dll"));
    CHECK_EQ(threadlooks::asked({driver, wait}), std::string("nvwgf2umx.dll"));  // at work in its own code
    CHECK_EQ(threadlooks::asked({{"ntdll.dll", ""}, ngx}), std::string("ntdll.dll from _nvngx.dll"));  // no name
    CHECK_EQ(threadlooks::asked({wait, waitEx}), std::string("NtWaitForSingleObject"));  // nobody's we know
    CHECK_EQ(threadlooks::asked({}), std::string("?"));
}

TEST(thread_looks_whose_libraries) {
    for (const char* m : {"sl.common.dll", "SL.Interposer.dll", "nvngx_dlss.dll", "_nvngx.dll", "NvAPI64.dll",
                          "uaRO-render64.exe"})
        CHECK(threadlooks::maker(m));
    for (const char* m : {"ntdll.dll", "KERNELBASE.dll", "wintrust.dll", "slc.dll", "D3D12Core.dll", ""})
        CHECK(!threadlooks::maker(m));
}

TEST(thread_looks_shares_by_the_time_between_them) {
    threadlooks::Tally t;
    CHECK(t.looks() == 0 && t.askedMost(3).empty() && t.stoodMost(3).empty());
    const Call wait{"ntdll.dll", "NtWaitForSingleObject"}, read{"ntdll.dll", "NtReadFile"}, ngx{"_nvngx.dll", ""};
    t.add({wait, {"wintrust.dll", "WinVerifyTrust"}, ngx}, 100);
    t.add({read, {"KERNELBASE.dll", "ReadFile"}, ngx}, 600);  // the look waited for: it stood there all the while
    t.add({wait, {"wintrust.dll", "WinVerifyTrust"}, ngx}, 200);
    t.add({ngx}, 100);
    CHECK_EQ(t.looks(), size_t(4));
    CHECK_EQ(t.askedMost(2), std::string("ReadFile from _nvngx.dll 60%, WinVerifyTrust from _nvngx.dll 30%"));
    CHECK_EQ(t.askedMost(9), std::string("ReadFile from _nvngx.dll 60%, WinVerifyTrust from _nvngx.dll 30%, "
                                         "_nvngx.dll 10%"));
    CHECK_EQ(t.stoodMost(9), std::string("NtReadFile 60%, NtWaitForSingleObject 30%, _nvngx.dll 10%"));
    t.add({}, 1000);  // a look that found no library on the stack: its time told all the same
    CHECK_EQ(t.askedMost(1), std::string("? 50%"));
    CHECK_EQ(t.stoodMost(1), std::string("NtReadFile 30%"));
}

TEST(thread_looks_silences_between_a_librarys_own_words) {
    threadlooks::Silences s;
    s.begin(1000);
    CHECK_EQ(s.longest(4000, 3), std::string());  // not a word: nothing to tell between
    s.said(1200, "Loading plugins");
    s.said(1250, "At least one plugin requires DRS");
    s.said(4650, "DRS loaded - app id 0");
    s.said(4700, "NGX loaded");
    CHECK_EQ(s.longest(6700, 2), std::string("3.4 s after \"At least one plugin requires DRS\", "
                                             "2.0 s after \"NGX loaded\""));
    CHECK_EQ(s.longest(6700, 9), std::string("3.4 s after \"At least one plugin requires DRS\", "
                                             "2.0 s after \"NGX loaded\", 0.2 s before its first word"));
    // begun anew: the words before it are another step's
    s.begin(7000);
    s.said(7300, "Device set");
    CHECK_EQ(s.longest(7900, 9), std::string("0.6 s after \"Device set\", 0.3 s before its first word"));
    CHECK_EQ(s.longest(7399, 9), std::string("0.3 s before its first word"));  // under a tenth: none
    s.begin(8000);
    CHECK_EQ(s.longest(9000, 9), std::string());
}

TEST(thread_looks_a_long_word_cut) {
    threadlooks::Silences s;
    s.begin(0);
    s.said(0, std::string(200, 'a'));
    CHECK_EQ(s.longest(1000, 1), "1.0 s after \"" + std::string(threadlooks::Silences::kWord, 'a') + "...\"");
    s.begin(0);
    // two bytes a letter: never cut in one's middle
    std::string cyr;
    for (int k = 0; k < 100; ++k) cyr += "\xD0\xB6";
    s.said(0, "a" + cyr);
    const std::string told = s.longest(1000, 1);
    CHECK_EQ(told.substr(told.size() - 6), std::string("\xD0\xB6...\""));
}

TEST(thread_looks_a_line_without_its_stamps) {
    const std::string line = "[05-24-01][streamline][info][tid:123][2s:119ms:004us]ota.cpp:86[check] read\r\n";
    CHECK_EQ(threadlooks::withoutStamps(line), std::string("ota.cpp:86[check] read"));
    CHECK_EQ(threadlooks::withoutStamps("plain"), std::string("plain"));
    CHECK_EQ(threadlooks::withoutStamps("[never closed"), std::string("[never closed"));
    CHECK_EQ(threadlooks::withoutStamps(""), std::string());
}
