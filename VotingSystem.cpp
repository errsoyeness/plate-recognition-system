#include "VotingSystem.h"
#include <iostream>

VotingSystem::VotingSystem() {
    reset();
}

void VotingSystem::reset() {
    plakaOylari.clear();
    sonOkunanPlaka = "";
    ardisikOkumaSayisi = 0;
    oylamaBaslangic = std::chrono::steady_clock::now();
}

VotingResult VotingSystem::addVote(const std::string& plate) {
    VotingResult result = {false, "", ""};
    
    if (plate.empty()) return result;

    // Oylama
    plakaOylari[plate]++;

    // Ardışık okuma kontrolü
    if (plate == sonOkunanPlaka) {
        ardisikOkumaSayisi++;
    } else {
        sonOkunanPlaka = plate;
        ardisikOkumaSayisi = 1;
    }

    // Zaman kontrolü
    auto simdi = std::chrono::steady_clock::now();
    double gecenSure = std::chrono::duration<double>(simdi - oylamaBaslangic).count();

    // En çok oy alan plakayı bul
    std::string enCokOyAlan = "";
    int maxOy = 0;
    for (const auto &p : plakaOylari) {
        if (p.second > maxOy) {
            maxOy = p.second;
            enCokOyAlan = p.first;
        }
    }

    // Kural 1: Ardışık Eşik
    if (ardisikOkumaSayisi >= ARDISIK_ESIK) {
        result.accepted = true;
        result.plate = plate;
        result.reason = std::to_string(ARDISIK_ESIK) + " ardisik okuma";
    }
    // Kural 2: Zaman Penceresi + Min Oy
    else if (gecenSure >= ZAMAN_ESIK && maxOy >= MIN_OY) {
        result.accepted = true;
        result.plate = enCokOyAlan;
        result.reason = std::to_string(maxOy) + " oy (" + std::to_string((int)gecenSure) + "sn)";
    }

    return result;
}

int VotingSystem::getVoteCount(const std::string& plate) {
    if (plakaOylari.find(plate) != plakaOylari.end()) {
        return plakaOylari[plate];
    }
    return 0;
}
