#ifndef CLOCK_UTILS_H
#define CLOCK_UTILS_H 

typedef struct
{
    int dia;
    int mes;
    int ano;
    char periodo[16];
} DataHoraSessao;

DataHoraSessao obter_data_hora_atual(void);

#endif