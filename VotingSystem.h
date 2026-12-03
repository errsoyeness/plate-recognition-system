#pragma once
#include <string>
#include <map>
#include <chrono>

struct VotingResult {
    bool accepted;
    std::string plate;
    std::string reason;
};

class VotingSystem {
public:
    VotingSystem();
    
    // Plaka okunduğunda çağrılır
    // Eğer kabul edilirse result.accepted = true döner
    VotingResult addVote(const std::string& plate);
    
    // Sistemi sıfırlar (yeni araç için)
    void reset();

    // Debug amaçlı bilgi almak istenirse
    int getVoteCount(const std::string& plate);

private:
    // Ayarlar (Constexpr daha iyi olabilir ama şimdilik const üye)
    const int ARDISIK_ESIK = 2;    // 2 ardışık okuma = kabul
    const double ZAMAN_ESIK = 1.0; // 1 saniye zaman penceresi
    const int MIN_OY = 2;          // Minimum oy sayısı

    // Durum Değişkenleri
    std::map<std::string, int> plakaOylari;
    std::string sonOkunanPlaka;
    int ardisikOkumaSayisi;
    std::chrono::steady_clock::time_point oylamaBaslangic;
};
