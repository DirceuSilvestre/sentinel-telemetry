#include <windows.h>
#include <tlhelp32.h>
#include <string.h>
#include <stdbool.h>
#include <stdio.h>

// Qual é o PID do executável X neste momento?
DWORD PID_atual(const char* nome_alvo)
{
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) { return 0; }
    PROCESSENTRY32 ficha;
    ficha.dwSize = sizeof(PROCESSENTRY32);
    if (Process32First(hSnapshot, &ficha))
    {
        do 
        {  
            if (_stricmp(ficha.szExeFile, nome_alvo) == 0)
            {
                CloseHandle(hSnapshot);
                return ficha.th32ProcessID;
            }
        } while (Process32Next(hSnapshot, &ficha));
    }
    CloseHandle(hSnapshot);
    return 0;
}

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
            }
        }
    }
    return 0;
}