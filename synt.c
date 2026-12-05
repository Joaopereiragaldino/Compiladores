#include "synt.h"

/*
O sintático recebe os tokens e verifica se eles formam declarações, comandos e expressões válidas.
*/

// Variaveis globais
type_token *lookahead;
int erro_sintatico = false; // vira true em qualquer erro, para main nao imprimir 'sucesso'
extern type_symbol_table_variables global_symbol_table_variables; // Tabela de simbolos global -> 
extern type_symbol_table_string symbol_table_string; // Tabela de simbolos de string
extern type_symbol_table_func symbol_table_func; // Tabela de simbolos de funcoes
extern char output_file_name[MAX_CHAR]; 
extern FILE *output_file;
// Essas variaveis ajudam a controlar a compilacao, nao existe um copia para cada chamada recursiva do programa gerado
static int current_function_return_type = 0;    // Tipo que a funcao em analise deve retornar
static int current_function_return_count = 0;   // Quantos comandos 'return' foram reconhecidos no corpo
static char current_function_return_label[MAX_TOKSZ];  // Nome de saida da funcao no assembly
static int last_expression_type = INT;  // Tipo atribuido a ultima expressao 
static int check_main = false;  // Verifique se o token seguinte vai ser MAIN

static int local_storage_size(int type) {
    return type == STRING ? MAX_CHAR : 8;
}

/*
* Funcao e chamada quando o nome da funcao ja foi consumido, entao o lookhead deve estar em '('
* Ela verifica os argumentos e pede pro gerador escrever as instrucoes para fazer a chamada da funcao
*/ 
static int parse_function_call(type_symbol_table_func_entry *func) {
    int argc = 0;       // Conta a quantidade de argumentos 
    int valid = true;   // Flag para saber se a funcao passou pelas verificacoes dessa funcao
    if (func == NULL || !match(OPEN_PAR)) return false;
    while (lookahead->tag != CLOSE_PAR && lookahead->tag != ENDTOKEN) {
        int expected_type;  // Armazena o tipo esperado 
        if (argc >= func->n_params) {
            printf("[ERRO SEMANTICO] Argumentos demais na chamada de '%s'.\n", func->name);
            erro_sintatico = true;
            return false;
        }
        expected_type = func->params[argc].type;    // Qual tipo deve ser recebido
        if (expected_type != INT && expected_type != CHAR) {
            printf("[ERRO SEMANTICO] Chamadas com parametros float/string nao sao suportadas nesta implementacao.\n");
            erro_sintatico = true;
            return false;
        }
        if (!E()) return false;
        if (last_expression_type != expected_type) {
            printf("[ERRO SEMANTICO] Tipo incompativel no argumento %d da funcao '%s'.\n", argc + 1, func->name);
            erro_sintatico = true;
            valid = false;
        }
        argc++;
        if (lookahead->tag == COMMA) {
            if (!match(COMMA)) return false;
        } else break;
    }
    if (!match(CLOSE_PAR)) return false;
    if (argc != func->n_params) {
        printf("[ERRO SEMANTICO] Quantidade de argumentos incorreta na chamada de '%s'.\n", func->name);
        erro_sintatico = true;
        valid = false;
    }
    if (!valid) return false;
    func->called = 1;
    gen_function_call(func->label, argc);
    last_expression_type = func->type;
    return true;
}

/**
 * @brief Verifica se o proximo caracter na cadeia eh o esperado
 */
int match(int token_tag) {
    if ( lookahead->tag == token_tag ) {
        lookahead = getToken();
        return true;
    }
    printf("[ERRO] Entrada inesperada: '%s' (Tag recebida: %d | Tag esperada: %d)\n", lookahead->lexema, lookahead->tag, token_tag);
    erro_sintatico = true;
    return false;
}

/**
 * @brief Regra de derivacao inicial que coordena a geracao do arquivo .asm
 */
int program(void) {
    int fechamento;
    int ok1, ok2;           // ok1 -> Armazena o retorno de declarations() e ok2 -> Armazena o retorno de statements()
    type_symbol_table_func_entry *func_main;

    check_main = false;

    gen_preambule();        // Escreve o cabeçalho do arquivo assembly
    ok1 = declarations();   // Analisa as declarações iniciais

    if (!ok1 || erro_sintatico) {
        return false;
    }

    // declaration() ja leu o int e deixou o token MAIN em lookahead.
    if (!check_main || lookahead->tag != MAIN) {
        printf("[ERRO] Esperada a funcao principal int main().\n");
        erro_sintatico = true;
        return false;
    }

    if (!match(MAIN)) return false;
    if (!match(OPEN_PAR)) return false;
    if (!match(CLOSE_PAR)) return false;

    gen_data_section();     // Gera a secao de dados usando as variaveis globais ja declaradas
    gen_preambule_code();   // Inicia a secao de instrucoes -> .text
    // Encerra a execucao do programa principal antes das funcoes
    // gen_preambule_code() ja emite esse encerramento depois do call de main.

    // Delimita a funcao principal com begin e end
    // Tambem aceita { e }
    if (lookahead->tag == BEGIN) {
        fechamento = END;
        if (!match(BEGIN)) return false;
    }
    else if (lookahead->tag == OPEN_BRACE) {
        fechamento = CLOSE_BRACE;
        if (!match(OPEN_BRACE)) return false;
    }
    else {
        printf("[ERRO] Esperado 'begin' ou '{' para iniciar o bloco principal.\n");
        erro_sintatico = true;
        return false;
    }

    // Cadastra main como uma funcao INT sem parametros
    func_main = sym_func_declare("main", INT, NULL, 0);
    if (func_main == NULL || sym_func_create_tsl(func_main) == NULL) {
        erro_sintatico = true;
        return false;
    }

    current_scope = func_main->tsl;
    current_function_return_type = INT;
    current_function_return_count = 0;
    strcpy(current_function_return_label, "return_func_main");

    // As declaracoes locais definem o espaco que main precisa na pilha
    ok1 = declarations();
    ok2 = false;

    if (ok1 && !erro_sintatico) {
        gen_label(func_main->label);
        gen_function_begin(current_scope->next_local_offset);

        ok2 = statements(); // Essa chamada analisa o bloco principal
    }

    current_scope = &global_symbol_table_variables;
    current_function_return_type = 0;

    // Vai interromper o processamento quando já existe um erro registrado,
    // evitando que um erro de atribuição seja confundido com o erro de que faltou end
    if (!ok1 || !ok2 || erro_sintatico) {
        return false;
    }

    if (!match(fechamento)) {
        return false;
    }

    if (current_function_return_count == 0) {
        printf("[ERRO SEMANTICO] A funcao 'main' deve conter ao menos um comando return.\n");
        erro_sintatico = true;
        return false;
    }

    // O retorno explicito de main chega ao _start e vira o codigo de saida.
    fprintf(output_file, "\txor eax, eax\n");
    gen_function_end(current_function_return_label);

    func_main->implemented = 1;
    func_main->called = 1;  // O ponto de entrada _start chama main

    // So analisa funcoes se o bloco principal foi encerrado corretamente
    if (!erro_sintatico) {
        func_codes();      // Compila o codigo das funcoes prototipadas
    }

    if (!erro_sintatico && lookahead->tag != ENDTOKEN) {
        printf("[ERRO] Encontrado codigo ou texto inesperado no fim do arquivo: '%s'\n",
               lookahead->lexema);
        erro_sintatico = true;
    }

    if (!erro_sintatico)
        gen_string_literals();

    return (ok1 == true) && (ok2 == true) && !erro_sintatico;
}

/**
 * @brief Regra de derivacao que implementa as funcoes prototipadas (Func_code)
 * Variaveis -> func_type = Guarda o tipo de retorno escrito na implementacao
 *              f_name = Guarda o nome da funcao
 *              func = Aponta para o cadastro da funcao na tabela de funcoes 
 *              cont_params = Conta os parametros ja analisados
 *              p_type = Guarda o tipo do parametro atual
 *              p_name = Guarda o nome do parametro atual
 * Analisa a implementação da funcao
 */
void func_codes(void) {
    // Usamos um while porque pode exister varias funcoes para implementar, cada passagem pelo laco e uma tentativa de analisar uma implementacao
    while (lookahead->tag == INT || lookahead->tag == FLOAT || lookahead->tag == CHAR || lookahead->tag == STRING) {
        int func_type = lookahead->tag;
        if(!match(lookahead->tag)) return; // Consome o tipo da funcao e passa o lookhead para o nome da funcao
        
        char f_name[MAX_CHAR];
        strcpy(f_name, lookahead->lexema);
        if(!match(ID)) return; // Consome o nome da funcao e passa o lookhead para o proximo item -> Esperado (
        
        // Verifica se a funcao foi prototipada
        type_symbol_table_func_entry *func = sym_func_find(f_name); // func nao vai ser uma nova funcao e nem um novo cadastro de funcao. 
        //Ele vai guardaro endereço do cadastro que já existe

        // A funcao nao foi prototipada
        if (func == NULL) {
            printf("[ERRO SEMANTICO] A funcao '%s' esta sendo implementada, mas nao foi declarada/prototipada.\n", f_name);
            erro_sintatico = true;
            return;
        }
        // A funcao ja foi implementada anteriormente
        if(func->implemented){
            printf("[ERRO SEMANTICO] A funcao '%s' ja foi implementada anteriormente.\n", f_name);
            erro_sintatico = true;
            return;
        }

        if (func_type != INT && func_type != CHAR) {
            printf("[ERRO SEMANTICO] Funcao '%s' possui tipo de retorno nao suportado; use int ou char.\n", f_name);
            erro_sintatico = true;
            return;
        }
        
        // O tipo da funcao no prototipo eh diferente do tipo da implementacao
        if(func->type != func_type){
            printf("[ERRO] O tipo da funcao prototipada é diferente do tipo que foi implementada\n");
            erro_sintatico = true;
            return;
        }

        if (!match(OPEN_PAR)) return;

        // Compara os parametros da implementacao com o prototipo
        int cont_params = 0;
        while (lookahead->tag != CLOSE_PAR && lookahead->tag != ENDTOKEN) {
            int p_type = lookahead->tag;
            if (p_type == INT || p_type == FLOAT || p_type == CHAR || p_type == STRING) {
                if (p_type != INT && p_type != CHAR) {
                    printf("[ERRO SEMANTICO] Parametro '%s' da funcao '%s' tem tipo nao suportado; use int ou char.\n",
                           lookahead->lexema, f_name);
                    erro_sintatico = true;
                    return;
                }
                if (!match(p_type)) return;

                char p_name[MAX_CHAR];
                strcpy(p_name, lookahead->lexema);
                if (!match(ID)) return;

                if (cont_params >= func->n_params) {
                    printf("[ERRO SEMANTICO] A implementacao da funcao '%s' possui mais parametros do que o prototipo (esperado: %d).\n", f_name, func->n_params);
                    erro_sintatico = true;
                    return;
                }

                if (func->params[cont_params].type != p_type) {
                    printf("[ERRO SEMANTICO] Tipo do parametro %d ('%s') incompativel com o prototipo na funcao '%s'.\n", cont_params + 1, p_name, f_name);
                    erro_sintatico = true;
                    return;
                }

                if (strcmp(func->params[cont_params].name, p_name) != 0) {
                    printf("[ERRO SEMANTICO] Nome do parametro %d ('%s') difere do nome no prototipo ('%s') na funcao '%s'.\n", cont_params + 1, p_name, func->params[cont_params].name, f_name);
                    erro_sintatico = true;
                    return;
                }

                cont_params++;

                if (lookahead->tag == COMMA) {
                    if (!match(COMMA)) return;
                    if (lookahead->tag != INT && lookahead->tag != FLOAT && lookahead->tag != CHAR && lookahead->tag != STRING) {
                        printf("[ERRO] Erro nos parametros da funcao '%s'. Obrigatorio um tipo de dado apos a virgula.\n", f_name);
                        erro_sintatico = true;
                        return;
                    }
                } else {
                    break;
                }
            } else {
                printf("[ERRO] Parametro invalido na implementacao da funcao '%s'.\n", f_name);
                erro_sintatico = true;
                return;
            }
        }

        if (!match(CLOSE_PAR)) return;

        if (cont_params != func->n_params) {
            printf("[ERRO SEMANTICO] Quantidade de parametros na implementacao de '%s' (%d) difere do prototipo (%d).\n",
                   f_name, cont_params, func->n_params);
            erro_sintatico = true;
            return;
        }

        snprintf(current_function_return_label, sizeof(current_function_return_label), "return_func_%s", f_name);
        current_function_return_type = func_type;
        current_function_return_count = 0;

        if (lookahead->tag == BEGIN) {
            if (!match(BEGIN)) return;
        } else if (lookahead->tag == OPEN_BRACE) {
            if (!match(OPEN_BRACE)) return;
        } else {
            printf("[ERRO] Esperado 'begin' ou '{' para iniciar o corpo da funcao '%s'.\n", f_name);
            erro_sintatico = true;
            return;
        }

        // Cria a TSL da funcao uma unica vez (inserida a esquerda da TSG) e define como escopo atual
        if (func->tsl == NULL) {
            if (sym_func_create_tsl(func) == NULL) {
                erro_sintatico = true;
                return;
            }
        }
        current_scope = func->tsl; // A variavel current_scope mostra qual o scope atual que estamos analisando

        if (!declarations() || erro_sintatico) {
            current_scope = &global_symbol_table_variables;
            return;
        }
        gen_label(func->label); // Declaracoes definem o tamanho do quadro local.
        gen_function_begin(current_scope->next_local_offset);
        if (!statements() || erro_sintatico) {
            current_scope = &global_symbol_table_variables;
            return;
        }

        current_scope = &global_symbol_table_variables; // Restaura o escopo global

        if (lookahead->tag == END) {
            if (!match(END)) return;
        } else if (lookahead->tag == CLOSE_BRACE) {
            if (!match(CLOSE_BRACE)) return;
        } else {
            printf("[ERRO] Esperado 'end' ou '}' para finalizar o corpo da funcao '%s'.\n", f_name);
            erro_sintatico = true;
            return;
        }

        if (current_function_return_count == 0) {
            printf("[ERRO SEMANTICO] A funcao '%s' deve conter ao menos um comando return.\n", f_name);
            erro_sintatico = true;
            return;
        }
        fprintf(output_file, "\txor eax, eax\n");
        gen_function_end(current_function_return_label);
        func->implemented = 1;
    }
    // Verifica se alguma funcao chamada nao foi implementada
    for (int i = 0; i < symbol_table_func.n_funcs; i++) {
        if (!symbol_table_func.funcs[i].implemented) {
            printf("[ERRO SEMANTICO] Funcao '%s' foi chamada, mas nao foi implementada.\n", symbol_table_func.funcs[i].name);
            erro_sintatico = true;
        }
    }
}
/**
 * @brief Processa o bloco continuo de declaracoes de variaveis
 */
int declarations(void) {
    int flag;
    //Laco para processamento continuo das declaracoes
    do {
        flag = declaration();
    } while ( flag == true );
    if (flag == false)
        return true;
    else
        return flag; 
}

/**
 * @brief Processa a declaracao de uma variavel individual (int, float, char, string)
 */
int declaration (void) {
    type_symbol_table_entry *search_symbol;
    type_symbol_table_func_entry *search_func_symbol;
    int ok1, ok2;
    char var_name[MAX_CHAR];
    int var_type;

    // Verifica o tipo da variavel
    var_type = lookahead->tag;
    if ( var_type == INT || var_type == FLOAT || var_type == CHAR || var_type == STRING ) { 
        match(var_type);

        if (lookahead->tag == MAIN && current_scope == &global_symbol_table_variables) {
            if (var_type != INT) {
                printf("[ERRO] A funcao main deve ter tipo int.\n");
                erro_sintatico = true;
                return false;
            }
            check_main = true;
            return false;
        }

        if (lookahead->tag == ID) {
            strcpy(var_name, lookahead->lexema);
            // Verifica duplicidade APENAS no escopo atual (permite shadowing entre TSL e TSG)
            search_symbol = sym_find(var_name, current_scope);

            if (search_symbol != NULL) {
                printf("[ERRO] Variavel '%s' ja declarada neste escopo.\n", var_name);
                erro_sintatico = true;
                return false;
            }
            ok1 = match(ID);

            //Verifica se, caso seja uma variável global, uma função com o mesmo nome existe
            if (lookahead->tag == SEMICOLON) {
                if (current_scope == &global_symbol_table_variables && sym_func_find(var_name) != NULL) {
                    printf("[ERRO] Identificador '%s' ja declarado como funcao.\n", var_name);
                    erro_sintatico = true;
                    return false;
                }

                void *value_initial = alloc_default_value(var_type);
                type_symbol_table_entry *declared = sym_declare(var_name, var_type, 0, value_initial, current_scope);
                if (declared == NULL) {
                    erro_sintatico = true;
                    return false;
                }
                if (current_scope != &global_symbol_table_variables) {
                    current_scope->next_local_offset += local_storage_size(var_type);
                    declared->addr = -current_scope->next_local_offset;
                }

                ok2 = match(SEMICOLON);
                return ok1 && ok2;
            } // Declaracao de FUNCAO (prototipo so permitido no escopo global)
            else if (lookahead->tag == OPEN_PAR) {
                if (current_scope != &global_symbol_table_variables) {
                    printf("[ERRO] Prototipo de funcao '%s' nao permitido dentro de escopo local.\n", var_name);
                    erro_sintatico = true;
                    return false;
                }
                search_func_symbol = sym_func_find(var_name);
                if (search_func_symbol != NULL) {
                    printf("[ERRO] Funcao '%s' ja declarada.\n", var_name);
                    erro_sintatico = true;
                    return false;
                }
                if (var_type != INT && var_type != CHAR) {
                    printf("[ERRO SEMANTICO] Funcao '%s' possui tipo de retorno nao suportado; use int ou char.\n", var_name);
                    erro_sintatico = true;
                    return false;
                }
                else {
                    if (!match(OPEN_PAR)) return false;
                    // Constroi a lista de parametros na TSF (nao insere na TSG; TSL sera criada na chamada/processamento)
                    type_symbol_table_entry parameters[MAX_PARAMS];
                    int n_params = 0;
                    char p_name[MAX_CHAR];
                    int p_type;

                    while (lookahead->tag != CLOSE_PAR && lookahead->tag != ENDTOKEN) {
                        p_type = lookahead->tag;
                        if (p_type == INT || p_type == FLOAT || p_type == CHAR || p_type == STRING) {
                            if (p_type != INT && p_type != CHAR) {
                                printf("[ERRO SEMANTICO] Parametro '%s' da funcao '%s' tem tipo nao suportado; use int ou char.\n",
                                       lookahead->lexema, var_name);
                                erro_sintatico = true;
                                return false;
                            }
                            if (n_params >= MAX_PARAMS) {
                                printf("[ERRO] Quantidade de parametros excede o limite maximo (%d) na declaracao da funcao '%s'.\n", MAX_PARAMS, var_name);
                                erro_sintatico = true;
                                return false;
                            }
                            if (!match(p_type)) return false;
                            strcpy(p_name, lookahead->lexema);
                            if (!match(ID)) return false;

                            // Verifica se o parametro esta duplicado na propria lista da funcao
                            int k;
                            for (k = 0; k < n_params; k++) {
                                if (strcmp(parameters[k].name, p_name) == 0) {
                                    printf("[ERRO] Parametro '%s' duplicado na declaracao da funcao '%s'.\n", p_name, var_name);
                                    erro_sintatico = true;
                                    return false;
                                }
                            }
                            parameters[n_params].type = p_type;
                            strcpy(parameters[n_params].name, p_name);
                            n_params++;

                            if (lookahead->tag == COMMA) {
                                if (!match(COMMA)) return false;
                                if (lookahead->tag != INT && lookahead->tag != FLOAT && lookahead->tag != CHAR && lookahead->tag != STRING) {
                                    printf("[ERRO] Erro na declaracao de parametro da funcao. Obrigatorio um tipo de dado apos a virgula.\n");
                                    erro_sintatico = true;
                                    return false;
                                }
                            }
                        } else {
                            break;
                        }
                    }
                    if (!match(CLOSE_PAR)) return false;
                    if (!match(SEMICOLON)) return false;
                    // Cadastra efetivamente a funcao na TSF com seus parametros e tsl = NULL
                    if (sym_func_declare(var_name, var_type, parameters, n_params) == NULL) {
                        erro_sintatico = true;
                        return false;
                    }
                    return true;
                }
            } 
            else {
                printf("[ERRO] Era esperado um ';' ou '(' para reconhecer declaracao de variavel, ou de funcao.\n");
                erro_sintatico = true;
                return false;
            }
        } 
        else {
            printf("[ERRO] Identificador de variavel esperado.\n");
            erro_sintatico = true;
            return false;
        }
    } 
    else if(var_type == IF          || 
            var_type == WHILE       || 
            var_type == READ        || 
            var_type == WRITE       || 
            var_type == ID          || 
            var_type == ENDTOKEN    || 
            var_type == END         || 
            var_type == CLOSE_BRACE ||
            var_type == BEGIN       ||
            var_type == RETURN      ||
            var_type == OPEN_BRACE) {
        return false;         
    } else {
        printf ("[ERRO] Tipo desconhecido na declaracao: %d %s.\n", lookahead->tag, lookahead->lexema);
        erro_sintatico = true;
        return false; 
    }
}

/**
 * @brief Processa o bloco continuo de comandos
 */
int statements (void) {
    int flag;
    //processa enquanto houver comandos
    do {
        flag = statement();
    } while ( flag == true );
    return lookahead->tag == ENDTOKEN ||
           lookahead->tag == END ||
           lookahead->tag == CLOSE_BRACE;
}
/**
 * @brief Processa os comandos de Atribuicao (ID = CONSTANTE ;)
 */
int statement (void) {
    char lexeme_of_id[MAX_CHAR];
    type_symbol_table_entry *search_symbol;
    type_symbol_table_func_entry *search_symbol_func;
    int ok1, ok2, ok3, ok4;
    char val_lexema[MAX_CHAR];

    if (lookahead->tag == ENDTOKEN || lookahead->tag == END || lookahead->tag == CLOSE_BRACE) {
        return false;
    }
    else if (lookahead->tag == READ){
        match(READ);
        strcpy(lexeme_of_id, lookahead->lexema);
        ok1 = match(ID);
        ok2 = match(SEMICOLON);

        if(ok1 && ok2){
            search_symbol = sym_find_scope(lexeme_of_id, current_scope);
            if(search_symbol != NULL){
                gen_read(lexeme_of_id);
                return true;
            }
            else {
                printf("[ERRO] Leitura de variável não declarada: '%s'\n", lexeme_of_id); erro_sintatico = true;
                return false;
            }
        }
        else {
            printf("[ERRO] Falha no reconhecimento da estrutura do READ, era esperado ID e ';'\n"); erro_sintatico = true;
            return false;
        }
    }
    else if(lookahead->tag == WRITE){
        match(WRITE);
        strcpy(lexeme_of_id, lookahead->lexema);
        ok1 = match(ID);
        ok2 = match(SEMICOLON);

        if(ok1 && ok2){
            search_symbol = sym_find_scope(lexeme_of_id, current_scope);
            if(search_symbol != NULL){
                gen_write(lexeme_of_id, search_symbol->type);
                return true;
            } else {
                printf("[ERRO] Escrita de variável não declarada: '%s'\n", lexeme_of_id); erro_sintatico = true;
                return false;
            }
        }
        else {
            printf("[ERRO] Falha no reconhecimento da estrutura do WRITE, era esperado ID e ';'\n"); erro_sintatico = true;
            return false;
        }
    }
    else if (lookahead->tag == RETURN) {
        if (current_function_return_type == 0) {
            printf("[ERRO SEMANTICO] Comando return fora de uma funcao.\n");
            erro_sintatico = true;
            return false;
        }
        if (!match(RETURN)){
            return false;
        }
        if (!E()){
            if(!erro_sintatico){
                printf("[ERRO] Esperada expressão depois de return.\n");
            }
            erro_sintatico = true;
            return false;
        }
        if (last_expression_type != current_function_return_type) {
            printf("[ERRO SEMANTICO] Tipo do valor retornado incompativel com o tipo declarado da funcao.\n");
            erro_sintatico = true;
            return false;
        }
        if (!match(SEMICOLON)) return false;
        current_function_return_count++;
        gen_return_value(current_function_return_label);
        return true;
    }
    else if (lookahead->tag == ID) { 
        char id_name[MAX_CHAR];
        strcpy(id_name,lookahead->lexema);
        match(ID);

        if(lookahead->tag == ASSIGN){
            match(ASSIGN);

            if(lookahead->tag == ERROR){
                printf("[ERRO LEXICO] %s\n", lookahead->lexema);
                erro_sintatico = true;
                return false;
            }
            search_symbol = sym_find_scope(id_name, current_scope);

            if (search_symbol == NULL) {
                printf("[ERRO] Atribuicao invalida: Variavel '%s' nao declarada.\n", id_name); 
                erro_sintatico = true;
                return false;
            }

            // O valor atribuido depende do tipo da variavel
            int tipo = search_symbol->type;
            int tag  = lookahead->tag;

            if (tipo == STRING) {
                if (tag != STRING_VAL) {
                    printf("[ERRO] Valor incompativel com a variavel string '%s'.\n", id_name);
                    erro_sintatico = true;
                    return false;
                }
                type_symbol_table_string_entry *literal = sym_string_find(lookahead->lexema);
                if (literal == NULL)
                    literal = sym_string_declare(lookahead->lexema);
                if (literal == NULL) {
                    erro_sintatico = true;
                    return false;
                }
                strcpy((char*)search_symbol->ptr_value, lookahead->lexema);
                genAssignString(id_name, literal);
                if (!match(STRING_VAL)) return false;
            }
            else if (tipo == CHAR) {
                if (tag == CHAR_VAL) {
                    *((char*)search_symbol->ptr_value) = lookahead->lexema[0];
                    genAssignChar(id_name, lookahead->lexema);
                    if (!match(CHAR_VAL)) return false;
                } else {
                    if (!E()) return false;
                    if (last_expression_type != CHAR) {
                        printf("[ERRO SEMANTICO] Tipo do resultado incompativel com a variavel char '%s'.\n", id_name);
                        erro_sintatico = true;
                        return false;
                    }
                    gen_assign_var(id_name);
                }
            }
            else if (tipo == FLOAT) {
                char val_float[MAX_CHAR];
                if (tag != NUM_FLOAT && tag != NUM_INT) {
                    printf("[ERRO] Valor incompativel com a variavel float '%s' (esperado: numero).\n", id_name);
                    erro_sintatico = true;
                    return false;
                }
                strcpy(val_float, lookahead->lexema);
                if (tag == NUM_INT) strcat(val_float, ".0"); 
                *((float*)search_symbol->ptr_value) = (float) atof(val_float);
                genAssignFloat(id_name, val_float);
                if (!match(tag)) return false;
            }
            else { // INT
                if (tag == STRING_VAL || tag == NUM_FLOAT) {
                    printf("[ERRO] Valor incompativel com a variavel int '%s'.\n", id_name);
                    erro_sintatico = true;
                    return false;
                }
                if (tag == NUM_INT && peekChar() == SEMICOLON) {
                    // Atribuicao de constante simples: a = 5;
                    *((int*)search_symbol->ptr_value) = atoi(lookahead->lexema);
                    genAssignInt(id_name, lookahead->lexema);
                    if (!match(NUM_INT)) return false;
                } else {
                    if (!E()) return false;
                    if (last_expression_type != INT) {
                        printf("[ERRO SEMANTICO] Tipo do resultado incompativel com a variavel int '%s'.\n", id_name);
                        erro_sintatico = true;
                        return false;
                    }
                    // Expressao aritmetica: o resultado esta no topo da pilha
                    gen_assign_var(id_name);
                }
            }
            return match(SEMICOLON);
        }
        // Verifica se eh uma chamada de funcao
        else if(lookahead->tag == OPEN_PAR){
            search_symbol_func = sym_func_find(id_name);
            if (search_symbol_func == NULL) {
                printf("[ERRO SEMANTICO] Funcao '%s' nao declarada/prototipada.\n", id_name);
                erro_sintatico = true;
                return false;
            }
            if (!parse_function_call(search_symbol_func)) return false;
            fprintf(output_file, "\tadd rsp, 8\n"); /* descarte do resultado */
            return match(SEMICOLON);
        }
        else {
            printf("[ERRO] Esperado '=' ou '(' apos o identificador '%s'.\n", id_name);
            erro_sintatico = true;
            return false;
        }
    }
    else if (lookahead->tag == IF) {
        char label_else[MAX_CHAR], label_end[MAX_CHAR];
        gen_label_name(label_else);
        gen_label_name(label_end);

        if(!match(IF)){
            return false;
        } 
        if(!match(OPEN_PAR)){
            return false;
        }
        
        // Se a expressao booleana estiver mal formada, emite erro
        if (!B()) {
            printf("[ERRO] Expressao mal formada no laco IF.\n"); erro_sintatico = true;
            return false;
        }
        
        if(!match(CLOSE_PAR)){
            return false;
        }
        gen_cond_jump(label_else);
        
        // Aceita tanto BEGIN/END quanto chaves { }
        if (lookahead->tag == BEGIN) {
            if (!match(BEGIN)) return false;
        } 
        else {
            if (!match(OPEN_BRACE)) return false;
        }

        // comandos de dentro
        if (!statements()) return false;

        // fechamento do bloco do if
        if (lookahead->tag == END) {
            if (!match(END)) return false;
        } 
        else {
            if (!match(CLOSE_BRACE)) return false;
        }

        gen_incond_jump(label_end);
        gen_label(label_else);

        if (lookahead->tag == ELSE) {
            if (!match(ELSE)) {
            return false;
            }
            // abertura do bloco do else
            if (lookahead->tag == BEGIN) {
                if (!match(BEGIN)) return false;
            } 
            else {
                if (!match(OPEN_BRACE)) return false;
            }

        if (!statements()){
            return false;
        }

        // fechamento do bloco do else
        if (lookahead->tag == END) {
            if (!match(END)){
                return false;
            }
        } 
        else {
            if (!match(CLOSE_BRACE)){
                return false;
            }
        }
    }
        gen_label(label_end);
        return true; // Retorna true para continuar processando proximos statements
    }
    else if (lookahead->tag == WHILE) {
    char label_begin[MAX_CHAR], label_end[MAX_CHAR];

    gen_label_name(label_begin);
    gen_label_name(label_end);

    if (!match(WHILE)){   
        return false;
    }
    if (!match(OPEN_PAR)){ 
        return false;
    }

    gen_label(label_begin);

    if (!B()) {
        printf("[ERRO] Expressao mal formada no WHILE.\n"); erro_sintatico = true;
        return false;
    }

    if (!match(CLOSE_PAR)){ 
        return false;
    }
    gen_cond_jump(label_end);

    // abertura do bloco
    if (lookahead->tag == BEGIN) {
        if (!match(BEGIN)){
            return false;
        }
    } 
    else {
        if (!match(OPEN_BRACE)){
            return false;
        }
    }

    if (!statements()){ 
        return false;
    }

    // fechamento do bloco
    if (lookahead->tag == END) {
        if (!match(END)){
            return false;
        }
    } 
    else {
        if (!match(CLOSE_BRACE)){
            return false;
        }
    }

    gen_incond_jump(label_begin);
    gen_label(label_end);
    return true;
    }
    
    printf("[ERRO] Comando desconhecido: '%s'\n", lookahead->lexema); erro_sintatico = true;
    return false;
}

/**
 * @brief Regra de derivação que analiza expressoes booleanas
 *        no padrao 'id op_rel expr'
 * 
 */
////// TODO
int B() {
    int b1 = B_term(); // Avalia lado esquerdo
    while (lookahead->tag == LG_OR) { // && e || tem prioridades diferentes
        match(LG_OR);
        int b2 = B_term(); // Avalia lado direito
        gen_or();
        b1 = b1 && b2;
    }
    return b1;
}

int B_term() {
    int b1 = B_fact();
    while (lookahead->tag == LG_AND) {
        match(LG_AND);
        int b2 = B_fact();
        gen_and();
        b1 = b1 && b2;
    }
    return b1;
}

int B_fact() {
    int operator;
    
    // Processa Expressoes Aritmeticas/Variaveis do Lado Esquerdo da comparacao
    int ok1 = E(); 
    
    if (boolOperator(&operator)) {
        // Processa Expressoes Aritmeticas/Variaveis do Lado Direito da comparacao
        int ok2 = E(); 
        
        if (ok1 && ok2) {
            gen_bool(operator);
            return true;
        }
    }
    return false;
}

int boolOperator(int *operator) {
    int lookahead_tag;
    lookahead_tag = lookahead->tag;
    *operator = -1;
    
    if (lookahead_tag == EQUAL ||
        lookahead_tag == NE ||
        lookahead_tag == LT ||
        lookahead_tag == GT ||
        lookahead_tag == LE ||
        lookahead_tag == GE) {
            *operator = lookahead_tag;
            match(lookahead_tag);
            return true;
    } else {
        printf("[ERRO] Operador relacional esperado.\n");
        erro_sintatico = true;
        return false;
    }
}

//------
/* Funções que representam a gramatica que reconhece expressoes aritmeticas */
/* Elaborada nas primeiras aulas */
int E() {
    int b1, b2 = false;
    b1 = T();
    if (b1) 
        b2 = ER();
    return b1 && b2;
}

int ER() {
    if (lookahead->tag == PLUS)  { 
        int b1, b2 = false;
        match(PLUS);
        b1 = T();
        genAdd();
        last_expression_type = INT;
        if (b1) 
            b2 = ER();
        return b1 && b2;
    } else if (lookahead->tag == MINUS) {
        int b1, b2 = false;
        match(MINUS);
        b1 = T();
        genSub();
        last_expression_type = INT;
        if (b1)
            b2 = ER();
        return b1 && b2;      
    } else if (lookahead->tag == CLOSE_PAR   ||
               lookahead->tag == ENDTOKEN    ||
               lookahead->tag == SEMICOLON   ||
               lookahead->tag == EQUAL       ||
               lookahead->tag == NE          ||
               lookahead->tag == LT          ||
               lookahead->tag == GT          ||
               lookahead->tag == LE          ||
               lookahead->tag == GE          ||
               lookahead->tag == LG_AND      ||
               lookahead->tag == LG_OR       ||
               lookahead->tag == COMMA) {
        return true;
    } else {
        return false;
    }
}

int T() {
    int b1, b2 = false;
    b1 = F();
    if (b1)
        b2 = TR();
    return b1 && b2;
}

int TR() {
    if (lookahead->tag == MULT) { 
        int b1, b2 = false;
        match(MULT);
        b1 = F();
        genMult();
        last_expression_type = INT;
        if (b1)
            b2 = TR();
        return b1 && b2;
    } else if (lookahead -> tag == DIV) {
        int b1, b2 = false;
        match(DIV);
        b1 = F();
        genDiv();
        last_expression_type = INT;
        if (b1)
            b2 = TR();
        return b1 && b2;
    } else if (lookahead->tag == PLUS        ||
               lookahead->tag == MINUS       ||
               lookahead->tag == CLOSE_PAR   ||
               lookahead->tag == ENDTOKEN    ||
               lookahead->tag == SEMICOLON   ||
               lookahead->tag == EQUAL       ||
               lookahead->tag == NE          ||
               lookahead->tag == LT          ||
               lookahead->tag == GT          ||
               lookahead->tag == LE          ||
               lookahead->tag == GE          ||
               lookahead->tag == LG_AND      ||
               lookahead->tag == LG_OR       ||
               lookahead->tag == COMMA) 
    {
        return true;
    } 
    else {
        return false;
    }
}

int F() {
    if (lookahead->tag == OPEN_PAR) {
        int b1, b2 = false;
        match(OPEN_PAR);
        b1 = E();
        if (b1)
            b2 = match(CLOSE_PAR);
        return b1 && b2;
    } else if (lookahead->tag == NUM_INT) {
        int b1;
        char lexema[MAX_TOKEN];
        strcpy(lexema, lookahead->lexema);
        b1 = match(NUM_INT);
        genNum(lexema);
        last_expression_type = INT;
        return b1;
    } else if (lookahead->tag == NUM_FLOAT) {
        // As contas sao feitas com inteiros (registradores de 64 bits)
        printf("[ERRO] Numero float '%s' nao e suportado em expressoes.\n", lookahead->lexema);
        erro_sintatico = true;
        return false;
    } else if (lookahead->tag == CHAR_VAL) {
        // 'a' vira o codigo ASCII (97), permitindo c == 'a'
        int b1;
        char lexema[MAX_TOKEN];
        sprintf(lexema, "%d", (unsigned char) lookahead->lexema[0]);
        b1 = match(CHAR_VAL);
        genNum(lexema);
        last_expression_type = CHAR;
        return b1;
    } else if (lookahead->tag == ID) {
        char lexema[MAX_TOKEN];
        type_symbol_table_entry *sym;
        int b1;
        strcpy(lexema, lookahead->lexema);
        sym = sym_find_scope(lexema, current_scope);
        if (sym == NULL && lookahead->tag == ID) {
            /* Funcao ou identificador nao declarado: consome o nome para
               distinguir a chamada do erro de variavel. */
            b1 = match(ID);
            if (lookahead->tag == OPEN_PAR) {
                type_symbol_table_func_entry *func = sym_func_find(lexema);
                if (func == NULL) {
                    printf("[ERRO SEMANTICO] Funcao '%s' nao declarada/prototipada.\n", lexema);
                    erro_sintatico = true;
                    return false;
                }
                return parse_function_call(func);
            }
            printf("[ERRO] Variavel '%s' nao declarada.\n", lexema);
            erro_sintatico = true;
            return false;
        }
        if (sym == NULL) return false;
        if (lookahead->tag == ID) {
            /* A funcao e reconhecida depois de consumir o identificador. */
            b1 = match(ID);
            if (lookahead->tag == OPEN_PAR) {
                type_symbol_table_func_entry *func = sym_func_find(lexema);
                if (func == NULL) {
                    printf("[ERRO SEMANTICO] '%s' nao e uma funcao declarada.\n", lexema);
                    erro_sintatico = true;
                    return false;
                }
                return parse_function_call(func);
            }
            if (sym->type == FLOAT || sym->type == STRING) {
                printf("[ERRO] Variavel '%s' (float/string) nao pode ser usada em expressoes.\n", lexema);
                erro_sintatico = true;
                return false;
            }
            last_expression_type = sym->type;
            if (sym->type == CHAR) gen_push_char(lexema);
            else gen_push_var(lexema);
            return b1;
        }
        return false;
    } else {
        return false;
    }
}
/*fim da importação */
//------

//--------------------- MAIN -----------------------
/**
 * @brief Funcao principal (main) do compilador
 * 
 * @return int 
 */
int main(int argc, char *argv[]) {

    // Inicializa a tabela de simbolo global
    initSymbolTableVariables(&global_symbol_table_variables);
    current_scope = &global_symbol_table_variables;
    initSymbolTableString();
    initSymbolTableFunc();

    int sucess;

    // Verifica a passagem de parametro
    if (argc != 2) {
        printf("[ERRO]\n\tÉ necessário informar um arquivo de entrada (código) como parâmetro.\n\n");
        exit(EXIT_FAILURE);
    }
    
    initLex(argv[1]); // Carrega o codigo
    lookahead = getToken(); // Inicializacao do lookhead

    // Abre o arquivo de saida 
    strcpy(output_file_name, argv[1]);
    strcat(output_file_name, ".asm");
    output_file = fopen(output_file_name, "w+");

    sucess = program(); // Chamada da derivacao/funcao inicial da gramatica

    printf("\n\n***Impressao da tabela de simbolos***\n");
    printSTVariables(&global_symbol_table_variables);
    printSTFunc();
    fclose(output_file);
    if (sucess == true && !erro_sintatico) {
        printf("Compilacao realizada com sucesso!\n");
        return 0;
    } else {
        printf("[ERRO] Falha na compilacao!\n");
        return 1;
    }
}
