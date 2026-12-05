#include "symbols.h"

//extern int nstringconsts;
//int sympos = 0;
//int nstringconsts = 0;
//int symfuncspos = 0; //Sera usado posteriormente
//int stack_pos = 0;

//Variaveis globais
type_symbol_table_variables global_symbol_table_variables;                      // Representa a TSG -> Tabela de simbolo global
type_symbol_table_variables *current_scope = &global_symbol_table_variables;    // Ponteiro para a tabela que esta sendo analisada atualmente
type_symbol_table_string symbol_table_string;                                   // Cadastro para constantes
type_symbol_table_func symbol_table_func;                                       // Cadastro para funcoes
 

/**
 * @brief Busca pelo simbolo/variavel na tabela de variaveis
 * 
 * @param char*
 * @param type_symbol_table_variables*
 * @return type_symbol_table_entry* 
 */
type_symbol_table_entry *sym_find(char *s, type_symbol_table_variables *stv) {
	int i;
	type_symbol_table_entry *symbol = NULL;
	for (i = 0; i < stv->n_variables; i++) {
		if (strcmp(stv->variable[i].name, s) == 0) {
			symbol = &(stv->variable[i]);
		}
	}
	return symbol;
}

/**
 * @brief Insere um novo simbolo/variavel na tabela de variaveis
 * 
 * @param name 
 * @param type 
 * @return type_symbol* 
 */
 type_symbol_table_entry *sym_declare(char *name, int type, void *ptr_value, type_symbol_table_variables *stv) {
	if (stv->n_variables < MAX_SYMBOLS) { //Verifica se eh possivel declarar mais variavel
		int n_var;
        n_var = stv->n_variables;
        stv->variable[n_var].type = type;
        stv->variable[n_var].slot = stv == &global_symbol_table_variables ? -1 : stv->next_slot++;
        stv->variable[n_var].ptr_value = ptr_value;
        strcpy(stv->variable[n_var].name, name);
        stv->n_variables++;
        return &(stv->variable[n_var]);
	} else {
        printf("[ERRO] Limite de declaracao (quantidade) de variaveis atingido.\n");
        return NULL;
    }
}

/**
 * @brief Busca pelo simbolo na tabela de STRINGS
 * 
 * @param char*
 * @return type_symbol_table_string_entry* 
 */
type_symbol_table_string_entry *sym_string_find(char *s) {
    int i;
    type_symbol_table_string_entry *str = NULL;
    for (i = 0; i < symbol_table_string.n_strings; i++ ) {
        if ( strcmp(symbol_table_string.string[i].value, s) == 0) {
            str = &(symbol_table_string.string[i]);
        }
    }
    return str;
}

/**
 * @brief Insere um novo simbolo na tabela de STRINGS
 * 
 * @param char*
 * @return type_symbol_table_string_entry* 
 */
type_symbol_table_string_entry *sym_string_declare(char *s) {
    static int str_label_count = 0;

    if ( symbol_table_string.n_strings < MAX_STRINGS && strlen(s) < MAX_STRINGSZ ) {
        int n_str;
        char str_name[MAX_TOKSZ];
        sprintf(str_name, "__str%d", str_label_count);
        n_str = symbol_table_string.n_strings;

        strcpy(symbol_table_string.string[n_str].value, s);
        strcpy(symbol_table_string.string[n_str].name, str_name);
        str_label_count++;
        symbol_table_string.n_strings++;
        return &(symbol_table_string.string[n_str]) ;
    } else {
        printf("[ERRO] Numero maximo de strings declaradas alcancado!\n");
        return NULL;
    }
}


/**
 * @brief Busca pelo simbolo na tabela de simbolos de funcoes
 * 
 * @return type_symbol_func_entry
 */
type_symbol_table_func_entry *sym_func_find(char *f_name){
    int i;
	type_symbol_table_func_entry *func;
    func = NULL;

	for (i = 0; i < symbol_table_func.n_funcs; i++) {
		if (strcmp(symbol_table_func.funcs[i].name, f_name) == 0) {
			func = &symbol_table_func.funcs[i];
		}
	}
	return func;
}


/**
 * @brief Insere um novo prototipo na tabela de funcoes.
 * 
 * @param name nome da funcao
 * @param type tipo da funcao
 * @param params lista de parametros
 * @param nparams quantidade de parametros
 * @return type_symbol_function_entry* posicao de memoria da funcao inserida 
 */
type_symbol_table_func_entry *sym_func_declare(char *name, int type, type_symbol_table_entry params[MAX_PARAMS], int n_params) {
    int i, pos;
    if (symbol_table_func.n_funcs < MAX_FUNCS) {
        pos = symbol_table_func.n_funcs;
        strcpy(symbol_table_func.funcs[pos].name, name);
        sprintf(symbol_table_func.funcs[pos].label,"label_func_%s", name);
        symbol_table_func.funcs[pos].type = type;    
        for (i = 0; i < n_params; i++) {
            strcpy(symbol_table_func.funcs[pos].params[i].name, params[i].name);
            symbol_table_func.funcs[pos].params[i].type = params[i].type;            
        }
        symbol_table_func.funcs[pos].n_params = n_params;
        symbol_table_func.funcs[pos].implemented = 0;
        symbol_table_func.funcs[pos].called = 0;
        symbol_table_func.funcs[pos].tsl = NULL;
        symbol_table_func.n_funcs++;
        return &symbol_table_func.funcs[pos];
    } else {
        printf("[ERRO] Limite de declaracao de funções atingido.");
    }
    return NULL;
}

/**
 * @brief Aloca e inicializa o valor padrao de uma variavel conforme o tipo.
 */
void *alloc_default_value(int type) {
    void *val = NULL;
    if (type == INT) {
        val = malloc(sizeof(int));
        *((int*)val) = 0;
    } else if (type == FLOAT) {
        val = malloc(sizeof(float));
        *((float*)val) = 0.0f;
    } else if (type == CHAR) {
        val = malloc(sizeof(char));
        *((char*)val) = '\0';
    } else if (type == STRING) {
        val = malloc(MAX_CHAR * sizeof(char));
        strcpy((char*)val, "");
    }
    return val;
}

/*
 * @brief uma TSL por funcao e registra seus parametros.
 * Insere a nova tabela no inicio da lista acessada por TSG.next.
 * O next da nova TSL aponta para a TSL anteriormente mais recente.
 */
type_symbol_table_variables *sym_func_create_tsl(type_symbol_table_func_entry *func) {
    if (func == NULL) {
        return NULL;
    }

    /* A funcao possui uma TSL de metadados; cada invocacao recebe um novo
       quadro de pilha, portanto recursao nao reutiliza valores locais. */
    if (func->tsl != NULL) {
        return func->tsl;
    }

    type_symbol_table_variables *new_tsl = (type_symbol_table_variables *) malloc(sizeof(type_symbol_table_variables));
    if (new_tsl == NULL) {
        printf("[ERRO] Falha ao alocar memoria para TSL da funcao '%s'.\n", func->name);
        return NULL;
    }

    initSymbolTableVariables(new_tsl);
    strcpy(new_tsl->activation_name, func->name);

    // Registra e inicializa os parametros na nova TSL (tratados como variaveis locais)
    int i;
    for (i = 0; i < func->n_params; i++) {
        void *val_init = alloc_default_value(func->params[i].type);
        if (sym_declare(func->params[i].name, func->params[i].type, val_init, new_tsl) == NULL) {
            free(new_tsl);
            return NULL;
        }
    }

    // Metodo para ligar a nova TSL na lista
    new_tsl->next = global_symbol_table_variables.next;
    global_symbol_table_variables.next = new_tsl;
    func->tsl = new_tsl;

    return new_tsl;
}

/*
 * @brief Primeiro procura a variavel na tabela local da funcao atual.
 * Se nao encontrar, procura na tabela global.
 * Retorna NULL se a variavel nao estiver em nenhuma dessas tabelas.
 */
type_symbol_table_entry *sym_find_scope(char *s, type_symbol_table_variables *lc_stv) {
    type_symbol_table_entry *symbol;

    if (lc_stv != NULL && lc_stv != &global_symbol_table_variables) {
        symbol = sym_find(s, lc_stv);
        if (symbol != NULL) {
            return symbol;
        }
    }

    return sym_find(s, &global_symbol_table_variables); //Sym_find vai retornar null se não encontrar
}

/**
 * @brief Inicializa tabela de simbolos de variaveis
 * 
 * @param stv 
 */
void initSymbolTableVariables(type_symbol_table_variables *stv) {
    int i;
    stv->n_variables = 0;
    for (i = 0; i < MAX_SYMBOLS; i++) {
        strcpy(stv->variable[i].name, "");
        stv->variable[i].type = -1;
        stv->variable[i].slot = -1;
        stv->variable[i].ptr_value = NULL;
    }
    stv->next = NULL;
    stv->next_slot = 0;
    strcpy(stv->activation_name, "");
}

/**
 * @brief Inicializa tabela de simbolos de strings
 * 
 */
void initSymbolTableString() {
    int i;
    symbol_table_string.n_strings = 0;
    for (i = 0; i < MAX_SYMBOLS; i++) {
        strcpy(symbol_table_string.string[i].name, "");
        strcpy(symbol_table_string.string[i].value, "");
    }
}

/**
 * @brief Inicializa tabela de simbolos de funcoes
 * 
 */
void initSymbolTableFunc() {
    int i;
    symbol_table_func.n_funcs = 0;
    for (i=0; i<MAX_FUNCS; i++) {
        strcpy(symbol_table_func.funcs[i].name, "");
        symbol_table_func.funcs[i].type = 0;
        symbol_table_func.funcs[i].n_params = 0;
        symbol_table_func.funcs[i].implemented = 0;
        symbol_table_func.funcs[i].called = 0;
        symbol_table_func.funcs[i].tsl = NULL;
    }
}

///Para DEBUG
void printSTVariables(type_symbol_table_variables *stv) {
    int i, n_var;
    printf("TABELA DE SIMBOLOS DE VARIAVEIS:\n");
    n_var = stv->n_variables;
    printf("Numero de variaveis = %d\n", n_var);
    for (i = 0; i < n_var; i++) {
        printf("\tvariavel[%d].name:%s\n", i, stv->variable[i].name);
        printf("\tvariavel[%d].slot:%d\n", i, stv->variable[i].slot);
        if(stv->variable[i].type == INT){
            printf("\tvariavel[%d].type: INT | value: %d\n", i, *((int*)stv->variable[i].ptr_value));
        }
        else if(stv->variable[i].type == FLOAT){
            printf("\tvariavel[%d].type: FLOAT | value: %.2f\n", i, *((float*)stv->variable[i].ptr_value));  
        }
        else if(stv->variable[i].type == CHAR){
            printf("\tvariavel[%d].type: CHAR | value: '%c'\n", i, *((char*)stv->variable[i].ptr_value));
        }
        else if(stv->variable[i].type == STRING){
            printf("\tvariavel[%d].type: STRING | value: \"%s\"\n", i, ((char*)stv->variable[i].ptr_value));
        }
    }
}

void printSTString() {
    int i, n_str;
    printf("TABELA DE SIMBOLOS DE STRINGS:\n");
    n_str = symbol_table_string.n_strings;
    printf("Numero de strings = %d\n", n_str);
    for (i = 0; i < n_str; i++) {
        printf("\tstring[%d].name:%s\n", i, symbol_table_string.string[i].name);
        printf("\tstring[%d].value:%s\n", i, symbol_table_string.string[i].value);
    }
}

///Para DEBUG - Impressao da tabela de simbolos de funcoes
void printSTFunc() {
    int i, j, n_func;
    printf("TABELA DE SIMBOLOS DE FUNCOES:\n");
    n_func = symbol_table_func.n_funcs;
    printf("Numero de funcoes cadastradas = %d\n", n_func);
    for (i = 0; i < n_func; i++) {
        printf("\tFuncao[%d].name: %s\n", i, symbol_table_func.funcs[i].name);
        printf("\tFuncao[%d].tipo: %d\n", i, symbol_table_func.funcs[i].type);
        printf("\tFuncao[%d].n_param: %d\n", i, symbol_table_func.funcs[i].n_params);
        printf("\tFuncao[%d].parametros:\n", i);
        for (j=0; j < symbol_table_func.funcs[i].n_params; j++) {
            printf("\t\ttipo: %d\n", symbol_table_func.funcs[i].params[j].type);
            printf("\t\tnome: %s\n", symbol_table_func.funcs[i].params[j].name);
        }
        if (symbol_table_func.funcs[i].tsl != NULL) {
        printf("\tFuncao[%d].TSL:\n", i);
        printSTVariables(symbol_table_func.funcs[i].tsl);
        }
    }
}
