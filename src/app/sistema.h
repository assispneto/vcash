// ----------------------------------------------------
// Aplicacao: inicializacao do hardware e deep sleep
// ----------------------------------------------------

// Unico lugar que liga os pinos (pinout.h) e os ajustes
// (app_config.h) aos modulos da camada HAL.
#pragma once

// Inicia todos os modulos de hardware.
// Retorna true se o ESP32 acordou pelo botao.
bool iniciarHardware();

// Desliga os perifericos com seguranca e entra em deep sleep.
// Acorda quando o botao for pressionado.
[[noreturn]] void entrarDeepSleep(bool porBateria);
