#include "watcher.h"

#include <tlhelp32.h>
#include <string.h>

DWORD PID_atual(const char* nome_alvo)
{
    // procura o processo de nome alvo
    // nos processos rodando na maquina
    // se nao encontrar retorna 0
    // se encontrar retorna o Process ID
    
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