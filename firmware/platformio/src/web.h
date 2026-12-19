// The board's own open Wi-Fi network and its control page (http://192.168.4.1).
#pragma once

void webBegin();
void webPoll();      // call often from loop()
int webClients();    // devices connected to the network
