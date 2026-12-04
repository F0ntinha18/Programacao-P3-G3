#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MAX_SENSORES 10
#define MAX_LEITURAS_SENSOR 100
#define LIMITE_LEITURAS 20
#define TAM_NOME 20
#define TAM_LINHA 200

typedef struct {
    char nome[TAM_NOME];
    double ganho;
    double desvio;
    double temp_min;
    double temp_max;
} FichaSensor;

typedef struct {
    int instante;
    int valor_bruto;
    double temperatura;
} Leitura;

typedef struct {
    const FichaSensor *ficha;
    Leitura leituras[MAX_LEITURAS_SENSOR];
    int total;
} RegistoSensor;

void limpar_fim_linha(char *str) {
    int i = 0;
    while (str[i] != '\0') {
        if (str[i] == '\n' || str[i] == '\r') {
            str[i] = '\0';
            break;
        }
        i++;
    }
}

int eh_comando_fim(const char *linha) {
    if (strcmp(linha, "FIM") == 0 || strcmp(linha, "fim") == 0) {
        return 1;
    }
    return 0;
}

int carregar_sensores_csv(const char *nome_ficheiro, FichaSensor *sensores, int max_sensores) {
    FILE *fp = fopen(nome_ficheiro, "r");
    if (fp == NULL) {
        fprintf(stderr, "Erro: nao foi possivel abrir o ficheiro %s.\n", nome_ficheiro);
        return -1;
    }

    char linha[TAM_LINHA];

    if (fgets(linha, sizeof(linha), fp) == NULL) {
        fprintf(stderr, "Erro: ficheiro %s vazio ou sem cabecalho.\n", nome_ficheiro);
        fclose(fp);
        return -1;
    }
    limpar_fim_linha(linha);

    if (strcmp(linha, "Nome,ganho,desvio,tMin,tMax") != 0) {
        fprintf(stderr, "Erro: cabecalho invalido em %s.\n", nome_ficheiro);
        fclose(fp);
        return -1;
    }

    int count = 0;
    while (fgets(linha, sizeof(linha), fp) != NULL) {
        limpar_fim_linha(linha);
        if (linha[0] == '\0') {
            continue; //Ignora linhas em branco 
        }

        if (count >= max_sensores) {
            //Ignorar dados para alem do 10.o sensor 
            continue;
        }

        char nome[TAM_NOME];
        double ganho, desvio, t_min, t_max;
        char extra;

        int lidos = sscanf(linha, " %19[^,],%lf,%lf,%lf,%lf %c",
                           nome, &ganho, &desvio, &t_min, &t_max, &extra);

        if (lidos != 5 || nome[0] == '\0') {
            fprintf(stderr, "Aviso: linha mal formatada em %s ignorada: %s\n", nome_ficheiro, linha);
            continue;
        }

        if (t_min > t_max) {
            fprintf(stderr, "Aviso: gama invalida (tMin > tMax) em %s ignorada: %s\n", nome_ficheiro, linha);
            continue;
        }

        strcpy(sensores[count].nome, nome);
        sensores[count].ganho = ganho;
        sensores[count].desvio = desvio;
        sensores[count].temp_min = t_min;
        sensores[count].temp_max = t_max;
        count++;
    }

    fclose(fp);

    if (count == 0) {
        fprintf(stderr, "Erro: o ficheiro %s nao contem sensores validos.\n", nome_ficheiro);
        return -1;
    }

    return count;
}

const FichaSensor *procurar_sensor(const char *id, const FichaSensor *sensores, int num_sensores) {
    for (int i = 0; i < num_sensores; i++) {
        if (strcmp((sensores + i)->nome, id) == 0) {
            return sensores + i;
        }
    }
    return NULL;
}

double converter_sensor(const FichaSensor *sensor, int valor_bruto) {
    return (sensor->ganho * (double)valor_bruto) / 1023.0 + sensor->desvio;
}

int verificar_valida(double temp, const FichaSensor *sensor) {
    if (temp < sensor->temp_min || temp > sensor->temp_max) {
        return 0;
    }
    return 1;
}


int parse_linha_leitura(const char *linha, int modo_csv, char *nome_sensor, int *instante, int *valor_bruto) {
    char extra;
    int lidos;

    if (modo_csv == 1) {
        lidos = sscanf(linha, " %19[^,],%d,%d %c", nome_sensor, instante, valor_bruto, &extra);
    } else {
        lidos = sscanf(linha, " %19s %d %d %c", nome_sensor, instante, valor_bruto, &extra);
    }

    if (lidos == 3) {
        return 1;
    }
    return 0;
}

void calcular_estatisticas(const double *temps, int tamanho,
                         double *p_min, double *p_max, double *p_media, double *p_desvio) {
    if (tamanho <= 0) {
        return;
    }

    *p_min = temps[0];
    *p_max = temps[0];
    double soma = 0.0;

    for (int i = 0; i < tamanho; i++) {
        if (temps[i] < *p_min) *p_min = temps[i];
        if (temps[i] > *p_max) *p_max = temps[i];
        soma += temps[i];
    }

    *p_media = soma / tamanho;

    double soma_quadrados = 0.0;
    for (int i = 0; i < tamanho; i++) {
        double diff = temps[i] - *p_media;
        soma_quadrados += diff * diff;
    }

    *p_desvio = sqrt(soma_quadrados / tamanho);
}

FILE *abrir_ficheiro_dados(int argc, char *argv[]) {
    char nome_ficheiro[TAM_LINHA];
    FILE *fp = NULL;

    if (argc >= 2) {
        fp = fopen(argv[1], "r");
        if (fp != NULL) {
            return fp;
        }
    }

    while (1) {
        printf("Nome do ficheiro de dados: ");
        if (fgets(nome_ficheiro, sizeof(nome_ficheiro), stdin) == NULL) {
            return NULL;
        }
        limpar_fim_linha(nome_ficheiro);

        if (nome_ficheiro[0] == '\0') {
            printf("Ficheiro nao encontrado\n");
            continue;
        }

        fp = fopen(nome_ficheiro, "r");
        if (fp != NULL) {
            return fp;
        }

        printf("Ficheiro nao encontrado\n");
    }
}

void mostrar_relatorio(const RegistoSensor *registos, int num_sensores) {
    printf("\n                RELATORIO FINAL                   \n");
    printf("Leituras registadas (sensor instante: valor -> temperatura):\n");

    for (int s = 0; s < num_sensores; s++) {
        for (int i = 0; i < registos[s].total; i++) {
            const Leitura *l = &registos[s].leituras[i];
            printf("%s %d: %d -> %.2f\n",
                   registos[s].ficha->nome, l->instante, l->valor_bruto, l->temperatura);
        }
    }

    for (int s = 0; s < num_sensores; s++) {
        if (registos[s].total > 0) {
            double temps_aux[MAX_LEITURAS_SENSOR];
            for (int i = 0; i < registos[s].total; i++) {
                temps_aux[i] = registos[s].leituras[i].temperatura;
            }

            double min, max, media, desvio;
            calcular_estatisticas(temps_aux, registos[s].total, &min, &max, &media, &desvio);

            printf("\n--- Sensor %s ---\n", registos[s].ficha->nome);
            printf("Número de valores lidos: %d\n", registos[s].total);
            printf("Temperatura mínima: %.2f\n", min);
            printf("Temperatura máxima: %.2f\n", max);
            printf("Temperatura média: %.2f\n", media);
            printf("Desvio-padrão: %.2f\n", desvio);
        }
    }
}

int main(int argc, char *argv[]) {

    int usar_ficheiro_dados = 1;

    FichaSensor sensores[MAX_SENSORES];
    int num_sensores = carregar_sensores_csv("sensores.csv", sensores, MAX_SENSORES);
    if (num_sensores < 0) {
        return 1;
    }

    RegistoSensor registos[MAX_SENSORES];
    for (int i = 0; i < num_sensores; i++) {
        registos[i].ficha = &sensores[i];
        registos[i].total = 0;
    }

    FILE *entrada = stdin;
    if (usar_ficheiro_dados == 1) {
        entrada = abrir_ficheiro_dados(argc, argv);
        if (entrada == NULL) {
            return 1;
        }

        char cabecalho[TAM_LINHA];
        if (fgets(cabecalho, sizeof(cabecalho), entrada) == NULL) {
            fprintf(stderr, "Erro: ficheiro de dados vazio ou sem cabecalho.\n");
            fclose(entrada);
            return 1;
        }
        limpar_fim_linha(cabecalho);

        if (strcmp(cabecalho, "sensor,instante,valor") != 0) {
            fprintf(stderr, "Erro: cabecalho invalido no ficheiro de dados.\n");
            fclose(entrada);
            return 1;
        }
    }

    char linha[TAM_LINHA];
    int leituras_contadas = 0; 

    while (leituras_contadas < LIMITE_LEITURAS) {
        if (fgets(linha, sizeof(linha), entrada) == NULL) {
            break;
        }
        limpar_fim_linha(linha);

        if (linha[0] == '\0') {
            continue;
        }

        if (eh_comando_fim(linha) == 1) {
            break;
        }

        char nome_sensor[TAM_NOME] = "";
        int instante = 0;
        int valor_bruto = 0;

        if (usar_ficheiro_dados == 1) {
            sscanf(linha, " %19[^,]", nome_sensor);
        } else {
            sscanf(linha, " %19s", nome_sensor);
        }

        const FichaSensor *sensor = procurar_sensor(nome_sensor, sensores, num_sensores);
        if (sensor == NULL) {
            printf("Sensor desconhecido\n");
            continue;
        }

        if (!parse_linha_leitura(linha, usar_ficheiro_dados, nome_sensor, &instante, &valor_bruto)) {
            printf("Linha inválida\n");
            continue; 
        }

        leituras_contadas++;
        double temp = converter_sensor(sensor, valor_bruto);

        if (!verificar_valida(temp, sensor)) {
            printf("Valor fora da gama\n");
            continue;
        }

        //Leitura valida 
        if (usar_ficheiro_dados == 1) {
            printf("[%s]: %.2f (t=%d)\n", sensor->nome, temp, instante);
        } else {
            printf("%.2f\n", temp);
        }

        int idx = (int)(sensor - sensores);
        if (registos[idx].total < MAX_LEITURAS_SENSOR) {
            RegistoSensor *reg = &registos[idx];
            reg->leituras[reg->total].instante = instante;
            reg->leituras[reg->total].valor_bruto = valor_bruto;
            reg->leituras[reg->total].temperatura = temp;
            reg->total++;
        }
    }

    if (entrada != stdin && entrada != NULL) {
        fclose(entrada);
    }

    mostrar_relatorio(registos, num_sensores);
    return 0;
}