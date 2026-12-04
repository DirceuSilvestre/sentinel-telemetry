# include "clock_utils.h"

#include <time.h>
#include <string.h>
#include <stdio.h>

DataHoraSessao obter_data_hora_atual(void)
{
    time_t agora;

    time(&agora);

    struct tm *info_tempo = localtime(&agora);

    DataHoraSessao SessaoAtual;

    SessaoAtual.dia = info_tempo->tm_mday;
    SessaoAtual.mes = info_tempo->tm_mon + 1;
    SessaoAtual.ano = info_tempo->tm_year + 1900;

    if (info_tempo->tm_hour >= 0 && info_tempo->tm_hour <= 5)
    {
        strcpy(SessaoAtual.periodo, "madrugada");
    }
    else if (info_tempo->tm_hour >= 6 && info_tempo->tm_hour <= 11)
    {
        strcpy(SessaoAtual.periodo, "manha");
    }
    else if (info_tempo->tm_hour >= 12 && info_tempo->tm_hour <= 17)
    {
        strcpy(SessaoAtual.periodo, "tarde");
    }
    else if (info_tempo->tm_hour >= 18 && info_tempo->tm_hour <= 23)
    {
        strcpy(SessaoAtual.periodo, "noite");
    }
    else
    {
        printf("Erro na funcao obter_data_hora_atual do arquivo clock_utils, revisao logica.\n");
    }
    return SessaoAtual;
}



