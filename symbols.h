/**
 * @file symbols.h
 * @author Prof. Ivairton M. Santos - UFMT - Computacao
 * @brief Modulo do gerador da tabela de simbolos
 * @version 0.1
 * @date 2022-02-04
 */

#ifndef _SYMBOLS_H_
#define _SYMBOLS_H_

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "struct_compiler.h"

#define MAX_SYMBOLS 4096
#define MAX_CHAR 32
#define MAX_PARAMS 8
#define MAX_FUNCS 64
#define MAX_STRINGSZ 512
#define MAX_STRINGS 64
#define MAX_TOKSZ 256 
/* Limite didatico de chamadas ativas simultaneas por funcao. */
#define MAX_ACTIVATION_DEPTH 128
#define ACTIVATION_SLOT_SIZE MAX_CHAR

// Entrada da tabela de simbolos de variaveis
struct st_symbol_table_entry {
    int type;               // Tipo declarado
    char name[MAX_TOKSZ];   // Nome 
    int slot;               // Indice do slot local; -1 para variaveis globais
    void *ptr_value;        // Usado para guardar o valor (INT, FLOAT, STRING, CHAR)
    // ptr_value aponta para memoria do compilador e nao armazena valores de execucao.
};
typedef struct st_symbol_table_entry type_symbol_table_entry;

// Tabela de simbolos de variaveis
struct st_symbol_table_variables {
    type_symbol_table_entry variable[MAX_SYMBOLS];  // Vetor que armazena as a variveis da tabela de simbolo 
    int n_variables;                                // Quantidade de variaveis que existe 
    struct st_symbol_table_variables *next;         // Ponteiro usado para interligar as TSs
    int next_slot;                                  // Proximo slot livre nesta tabela local
    char activation_name[MAX_TOKSZ];                // Nome usado para a area de ativacoes gerada
};
typedef struct st_symbol_table_variables type_symbol_table_variables;

// Entrada da tabela de simbolos de strings
struct st_sym_string_entry {
    char name[MAX_TOKSZ];
    char value[MAX_STRINGSZ];
};
typedef struct st_sym_string_entry type_symbol_table_string_entry;

// tabela de simbolos de strings
struct st_symbol_table_strings {
    type_symbol_table_string_entry string[MAX_SYMBOLS];
    int n_strings;
};
typedef struct st_symbol_table_strings type_symbol_table_string;


// Entrada da tabela de simbolos para funcoes
struct st_symbol_func_entry {
    int type;
    char name[MAX_TOKSZ];
    char label[MAX_TOKSZ];
    type_symbol_table_entry params[MAX_PARAMS];
    int n_params;
    int implemented; // Flag para verificar se a funcao foi implementada
    int called; // Flag para verificar se a funcao foi chamada
    type_symbol_table_variables *tsl;
};
typedef struct st_symbol_func_entry type_symbol_table_func_entry;

// Tabela de simbolos de funcoes
struct st_symbol_func {
    type_symbol_table_func_entry funcs[MAX_FUNCS];
    int n_funcs;
};
typedef struct st_symbol_func type_symbol_table_func;



// Tabela de simbolos global e ponteiro de escopo atual
extern type_symbol_table_variables global_symbol_table_variables;
extern type_symbol_table_variables *current_scope;

// Prototipos

// Manipulacao da TS de variaveis
type_symbol_table_entry *sym_find(char *s, type_symbol_table_variables *stv);
type_symbol_table_entry *sym_declare(char *name, int type, void *ptr_value, type_symbol_table_variables *stv);
void *alloc_default_value(int type);
// Manipulacao da TS de strings
type_symbol_table_string_entry *sym_string_find(char *s);
type_symbol_table_string_entry *sym_string_declare(char *s);
//Manipulacao da TS de funcoes
type_symbol_table_func_entry *sym_func_find(char *f_name);
type_symbol_table_func_entry *sym_func_declare(char *name, int type, type_symbol_table_entry params[MAX_PARAMS], int n_params);
type_symbol_table_entry *sym_find_scope(char *s, type_symbol_table_variables *lc_stv);
type_symbol_table_variables *sym_func_create_tsl(type_symbol_table_func_entry *func);

void initSymbolTableVariables(type_symbol_table_variables *stv);
void initSymbolTableString();
void initSymbolTableFunc();

//Funcoes destinadas a DEBUG
void printSTVariables(type_symbol_table_variables *stv);
void printSTString();
void printSTFunc();

#endif //_SYMBOLS_H_
