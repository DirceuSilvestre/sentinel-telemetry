#include "watcher.h"
#include "clock_utils.h"

#include <windows.h>
#include <stdbool.h>
#include <stdio.h>



// Qual é o Process ID do executável X neste momento?

int main(void)
{
    printf("Iniciando o processo de busca.\n");
    while(true)
    {
        DWORD resultado;
        resultado = PID_atual("hl.exe");
        if (resultado == 0)
        {
            Sleep(2000);
        }
        else
        {
            printf("Jogo detectado PID %lu\n", resultado);
            HANDLE jogo_iniciado = OpenProcess(SYNCHRONIZE, false, resultado);
            if (jogo_iniciado != NULL)
            {
                ULONGLONG inicio_tempo = GetTickCount();
                WaitForSingleObject(jogo_iniciado, INFINITE);
                ULONGLONG final_tempo = GetTickCount();
                CloseHandle(jogo_iniciado);
                ULONGLONG tempo = (final_tempo - inicio_tempo)/1000;
                int hora = tempo/3600;
                int minuto = (tempo%3600)/60;
                int segundo = tempo%60;
                printf("Partida encerrada!\nDuracao:\n");
                printf("%dh %dm %ds\n", hora, minuto, segundo);
                DataHoraSessao SessaoAtual;
                SessaoAtual = obter_data_hora_atual();
                printf("%s - %d/%d/%d\n", SessaoAtual.periodo, SessaoAtual.dia, SessaoAtual.mes, SessaoAtual.ano);
            }
        }
    }
    return 0;
}