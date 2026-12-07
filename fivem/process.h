// Harici process erişimi: OpenProcess + ReadProcessMemory, yazma yok.
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <vector>
#include <string>

namespace mem {

// FiveM oyun süreci. Sürüm değiştikçe isim de değişiyor, hepsini deniyoruz.
bool      Attach();
bool      Attach(const wchar_t* exeName);
bool      Attached();
void      Detach();
bool      Alive();                     // süreç hâlâ açık mı

uintptr_t Base();                      // oyun modülünün (GTA5) taban adresi
size_t    Size();                      // modül boyutu
HWND      Window();                    // oyun penceresi (overlay'i hizalamak için)
DWORD     Pid();

bool      ReadRaw(uintptr_t addr, void* out, size_t n);
bool      WriteRaw(uintptr_t addr, const void* src, size_t n);
bool      CanWrite();           // yazma hakkı alınabildi mi

// tanılama
const wchar_t* ProcName();      // bulunan exe adı
DWORD     LastError();          // son OpenProcess/modül hatası
int       Candidates();         // isme uyan kaç süreç görüldü
int       BuildFromName();      // FiveM_bXXXX_GTAProcess.exe → XXXX, yoksa 0

template <class T>
inline T Read(uintptr_t addr) {
    T v{};
    ReadRaw(addr, &v, sizeof(T));
    return v;
}
template <class T>
inline bool ReadInto(uintptr_t addr, T& out) {
    return ReadRaw(addr, &out, sizeof(T));
}
template <class T>
inline bool Write(uintptr_t addr, const T& v) {
    return WriteRaw(addr, &v, sizeof(T));
}

// "48 8B 05 ? ? ? ? 45 33" biçiminde imza araması. Bulunamazsa 0.
uintptr_t Scan(const char* pattern);

// RIP-göreli adres çözümü: `at` komutun başı, `opOffset` 4 baytlık yerin indisi,
// `instrLen` komutun toplam uzunluğu.
uintptr_t Rip(uintptr_t at, int opOffset, int instrLen);

} // namespace mem
