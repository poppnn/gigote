#pragma once
#include <cstdint>

// Bluetooth : les G pour la page G-meter d'un M5Dial, et la mise à jour de Gigote par ce M5Dial.
enum State : uint8_t { SENSOR_ERROR, CALIBRATING, READY };

void bleInit();
void sendLive(State state, float right = 0, float front = 0);  // en g ; rien n'est envoyé si personne n'écoute
float bleUpdate();   // part reçue d'une mise à jour en cours (0..1), -1 sinon
void bleForget();    // oublie le M5Dial connu et redémarre : le prochain sera accepté

extern bool recording;  // main.cpp : pas de mise à jour (donc pas de redémarrage) pendant un enregistrement
