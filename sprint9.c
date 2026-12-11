#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define TAM_NOME 20
#define TAM_LINHA 200
#define LIMITE_LEITURAS_V9_1 20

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
    Leitura *leituras;
    int total;
    int capacidade;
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

void copiar_texto(char *destino, const char *origem, int max_chars) {
    int i = 0;
    while (i < max_chars - 1 && origem[i] != '\0') {
        destino[i] = origem[i];
        i++;
    }
    destino[i] = '\0';
}

int strings_iguais(const char *a, const char *b) {
    int i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return (a[i] == '\0' && b[i] == '\0') ? 1 : 0;
}

int eh_comando_fim(const char *linha) {
    return (strings_iguais(linha, "FIM") || strings_iguais(linha, "fim")) ? 1 : 0;
}

/* Retorna >= 0 (numero de sensores) em sucesso, -1 em erro de ficheiro/formato,
   -2 em falta de memoria. */
int carregar_sensores_csv(const char *nome_ficheiro, FichaSensor **sensores_out) {
    *sensores_out = NULL;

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

    if (!strings_iguais(linha, "Nome,ganho,desvio,tMin,tMax")) {
        fprintf(stderr, "Erro: cabecalho invalido em %s.\n", nome_ficheiro);
        fclose(fp);
        return -1;
    }

    FichaSensor *sensores = NULL;
    int count = 0;
    int capacidade = 0;

    while (fgets(linha, sizeof(linha), fp) != NULL) {
        limpar_fim_linha(linha);
        if (linha[0] == '\0') {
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

        if (count == capacidade) {
            int nova_cap = (capacidade == 0) ? 4 : capacidade * 2;
            FichaSensor *novo_bloco = malloc((size_t)nova_cap * sizeof(FichaSensor));
            if (novo_bloco == NULL) {
                fprintf(stderr, "Erro: memoria insuficiente ao carregar sensores.\n");
                fclose(fp);
                return -2;
            }
            for (int i = 0; i < count; i++) {
                novo_bloco[i] = sensores[i];
            }
            sensores = novo_bloco;
            capacidade = nova_cap;
        }

        copiar_texto(sensores[count].nome, nome, TAM_NOME);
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

    *sensores_out = sensores;
    return count;
}

const FichaSensor *procurar_sensor(const char *id, const FichaSensor *sensores, int num_sensores) {
    for (int i = 0; i < num_sensores; i++) {
        if (strings_iguais(sensores[i].nome, id)) {
            return &sensores[i];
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

    return (lidos == 3) ? 1 : 0;
}

/* Retorna 1 se guardou com sucesso, 0 se falhou a alocacao de memoria. */
int adicionar_leitura(RegistoSensor *reg, int instante, int valor_bruto, double temperatura) {
    if (reg->total == reg->capacidade) {
        int nova_cap = (reg->capacidade == 0) ? 4 : reg->capacidade * 2;
        Leitura *novo_bloco = malloc((size_t)nova_cap * sizeof(Leitura));
        if (novo_bloco == NULL) {
            return 0;
        }
        for (int i = 0; i < reg->total; i++) {
            novo_bloco[i] = reg->leituras[i];
        }
        reg->leituras = novo_bloco;
        reg->capacidade = nova_cap;
    }

    reg->leituras[reg->total].instante = instante;
    reg->leituras[reg->total].valor_bruto = valor_bruto;
    reg->leituras[reg->total].temperatura = temperatura;
    reg->total++;
    return 1;
}

void calcular_estatisticas(const Leitura *leituras, int tamanho,
                         double *p_min, double *p_max, double *p_media, double *p_desvio) {
    if (tamanho <= 0) {
        return;
    }

    *p_min = leituras[0].temperatura;
    *p_max = leituras[0].temperatura;
    double soma = 0.0;

    for (int i = 0; i < tamanho; i++) {
        double t = leituras[i].temperatura;
        if (t < *p_min) *p_min = t;
        if (t > *p_max) *p_max = t;
        soma += t;
    }

    *p_media = soma / tamanho;

    double soma_quadrados = 0.0;
    for (int i = 0; i < tamanho; i++) {
        double diff = leituras[i].temperatura - *p_media;
        soma_quadrados += diff * diff;
    }

    *p_desvio = sqrt(soma_quadrados / tamanho);
}

FILE *abrir_e_validar_ficheiro_dados(const char *nome_ficheiro, int emitir_aviso) {
    if (nome_ficheiro == NULL || nome_ficheiro[0] == '\0') {
        if (emitir_aviso) {
            fprintf(stderr, "Aviso: nome de ficheiro invalido.\n");
        }
        return NULL;
    }

    FILE *fp = fopen(nome_ficheiro, "r");
    if (fp == NULL) {
        if (emitir_aviso) {
            fprintf(stderr, "Aviso: nao foi possivel abrir o ficheiro %s.\n", nome_ficheiro);
        }
        return NULL;
    }

    char cabecalho[TAM_LINHA];
    if (fgets(cabecalho, sizeof(cabecalho), fp) == NULL) {
        if (emitir_aviso) {
            fprintf(stderr, "Aviso: ficheiro %s vazio ou sem cabecalho valido.\n", nome_ficheiro);
        }
        fclose(fp);
        return NULL;
    }
    limpar_fim_linha(cabecalho);

    if (!strings_iguais(cabecalho, "sensor,instante,valor")) {
        if (emitir_aviso) {
            fprintf(stderr, "Aviso: cabecalho invalido no ficheiro %s.\n", nome_ficheiro);
        }
        fclose(fp);
        return NULL;
    }

    return fp;
}

FILE *pedir_ficheiro_interativo(void) {
    char nome_ficheiro[TAM_LINHA];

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

        FILE *fp = abrir_e_validar_ficheiro_dados(nome_ficheiro, 0);
        if (fp != NULL) {
            return fp;
        }

        printf("Ficheiro nao encontrado\n");
    }
}

int processar_fluxo_leituras(FILE *entrada, int modo_csv,
                           const FichaSensor *sensores, int num_sensores,
                           RegistoSensor *registos, int limitar_20) {
    char linha[TAM_LINHA];
    int leituras_contadas = 0;

    while (!limitar_20 || leituras_contadas < LIMITE_LEITURAS_V9_1) {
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

        if (modo_csv == 1) {
            sscanf(linha, " %19[^,]", nome_sensor);
        } else {
            sscanf(linha, " %19s", nome_sensor);
        }

        const FichaSensor *sensor = procurar_sensor(nome_sensor, sensores, num_sensores);
        if (sensor == NULL) {
            printf("Sensor desconhecido\n");
            continue;
        }

        if (!parse_linha_leitura(linha, modo_csv, nome_sensor, &instante, &valor_bruto)) {
            printf("Linha inválida\n");
            continue;
        }

        leituras_contadas++;
        double temp = converter_sensor(sensor, valor_bruto);

        if (!verificar_valida(temp, sensor)) {
            printf("Valor fora da gama\n");
            continue;
        }

        if (modo_csv == 1) {
            printf("[%s]: %.2f (t=%d)\n", sensor->nome, temp, instante);
        } else {
            printf("%.2f\n", temp);
        }

        int idx = (int)(sensor - sensores);
        if (!adicionar_leitura(&registos[idx], instante, valor_bruto, temp)) {
            fprintf(stderr, "Aviso: memoria insuficiente para guardar mais leituras.\n");
            return 0;
        }
    }

    return 1;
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
            double min, max, media, desvio;
            calcular_estatisticas(registos[s].leituras, registos[s].total,
                                &min, &max, &media, &desvio);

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
    int limitar_20 = 0; /* 0 para v9-2/v9-3; colocar 1 para v9-1 */

    FichaSensor *sensores = NULL;
    int num_sensores = carregar_sensores_csv("sensores.csv", &sensores);
    if (num_sensores < 0) {
        return 1;
    }

    RegistoSensor *registos = calloc((size_t)num_sensores, sizeof(RegistoSensor));
    if (registos == NULL) {
        fprintf(stderr, "Erro: memoria insuficiente para registos dos sensores.\n");
        return 1;
    }

    for (int i = 0; i < num_sensores; i++) {
        registos[i].ficha = &sensores[i];
        registos[i].leituras = NULL;
        registos[i].total = 0;
        registos[i].capacidade = 0;
    }

    int algum_ficheiro_cli_valido = 0;
    int sem_memoria = 0;

    if (argc >= 2) {
        for (int a = 1; a < argc; a++) {
            FILE *fp = abrir_e_validar_ficheiro_dados(argv[a], 1);
            if (fp == NULL) {
                continue;
            }
            algum_ficheiro_cli_valido = 1;
            int ok = processar_fluxo_leituras(fp, 1, sensores, num_sensores, registos, limitar_20);
            fclose(fp);
            if (!ok) {
                sem_memoria = 1;
                break;
            }
        }
    }

    if (!algum_ficheiro_cli_valido && !sem_memoria) {
        FILE *fp = pedir_ficheiro_interativo();
        if (fp == NULL) {
            return 1;
        }
        processar_fluxo_leituras(fp, 1, sensores, num_sensores, registos, limitar_20);
        fclose(fp);
    }

    mostrar_relatorio(registos, num_sensores);
    return 0;
}