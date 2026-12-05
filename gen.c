// Inclusao do cabecalho
#include "gen.h"

// Inclusao explicita de variaveis globais de outro contexto (symbols.h)
extern type_symbol_table_variables global_symbol_table_variables;
extern type_symbol_table_variables *current_scope;
extern type_symbol_table_string symbol_table_string;
extern type_symbol_table_func symbol_table_func;
char output_file_name[MAX_CHAR];
FILE *output_file;

static type_symbol_table_entry *resolve_symbol(char *id, int *is_local) {
    type_symbol_table_entry *sym = NULL;
    *is_local = false;
    if (current_scope != NULL && current_scope != &global_symbol_table_variables) {
        sym = sym_find(id, current_scope);
        if (sym != NULL) {
            *is_local = true;
            return sym;
        }
    }
    return sym_find(id, &global_symbol_table_variables);
}

static int activation_row_size(type_symbol_table_variables *tsl) {
    int size = tsl->next_slot * ACTIVATION_SLOT_SIZE;
    return size > 0 ? size : 1;
}

static void gen_activation_base(char *function_name) {
    int row_size = activation_row_size(current_scope);
    fprintf(output_file, "\tmov r10, [rel __compiler_depth_%s]\n", function_name);
    fprintf(output_file, "\tdec r10\n\timul r10, %d\n", row_size);
    fprintf(output_file, "\tlea r11, [rel __compiler_slots_%s]\n", function_name);
    fprintf(output_file, "\tadd r11, r10\n");
}

static void gen_symbol_address(char *id, char *reg) {
    int is_local;
    type_symbol_table_entry *sym = resolve_symbol(id, &is_local);
    if (sym != NULL && is_local) {
        gen_activation_base(current_scope->activation_name);
        fprintf(output_file, "\tlea %s, [r11 + %d]\n", reg, sym->slot * ACTIVATION_SLOT_SIZE);
    } else {
        fprintf(output_file, "\tlea %s, [rel %s]\n", reg, id);
    }
}

/**
 * @brief Funcao que gera codigo de montagem para SOMA
 * 
 */
void genAdd() {
    fprintf(output_file, "\tpop rax\n");
    fprintf(output_file, "\tpop rbx\n");
    fprintf(output_file, "\tadd rax,rbx\n");
    fprintf(output_file, "\tpush rax\n");
}

/**
 * @brief Funcao que gera codigo de montagem para SUBTRACAO
 * 
 */
void genSub() {
    fprintf(output_file, "\tpop rbx\n");
    fprintf(output_file, "\tpop rax\n");
    fprintf(output_file, "\tsub rax,rbx\n");
    fprintf(output_file, "\tpush rax\n");
}

/**
 * @brief Funcao que gera codigo de montagem para MULTIPLICACAO
 * 
 */
void genMult() {
    fprintf(output_file, "\tpop rax\n");
    fprintf(output_file, "\tpop rbx\n");
    fprintf(output_file, "\timul rax,rbx\n");
    fprintf(output_file, "\tpush rax\n");
}

/**
 * @brief Funcao que gera codigo de montagem para DIVISAO
 * 
 */
void genDiv() {
    fprintf(output_file, "\tpop rbx\n");
    fprintf(output_file, "\tpop rax\n");
    fprintf(output_file, "\tcqo\n");
    fprintf(output_file, "\tidiv rbx\n");
    fprintf(output_file, "\tpush rax\n");
}

void gen_and(void) {
    fprintf(output_file, "\t; AND Logico (&&)\n");
    fprintf(output_file, "\tpop rax\n");
    fprintf(output_file, "\tpop rbx\n");
    fprintf(output_file, "\tand rax, rbx\n");
    fprintf(output_file, "\tpush rax\n");
}

void gen_or(void) {
    fprintf(output_file, "\t; OR Logico (||)\n");
    fprintf(output_file, "\tpop rax\n");
    fprintf(output_file, "\tpop rbx\n");
    fprintf(output_file, "\tor rax, rbx\n");
    fprintf(output_file, "\tpush rax\n");
}

/**
 * @brief Gera o salto para chamada de funcao, salvando retorno
 */
void gen_jal(char *label) {
    fprintf(output_file, "\t;chamada de funcao\n");
    fprintf(output_file, "\tcall %s\n", label);
}

void gen_function_call(char *label, int argc) {
    fprintf(output_file, "\tcall %s\n", label);
    if (argc > 0) fprintf(output_file, "\tadd rsp, %d\n", argc * 8);
    fprintf(output_file, "\tpush rax\n");
}

void gen_function_begin(type_symbol_table_func_entry *func) {
    int i;
    int row_size = activation_row_size(func->tsl);
    fprintf(output_file, "\tmov r10, [rel __compiler_depth_%s]\n", func->name);
    fprintf(output_file, "\tcmp r10, %d\n\tjae __compiler_activation_overflow\n", MAX_ACTIVATION_DEPTH);
    fprintf(output_file, "\tinc qword [rel __compiler_depth_%s]\n", func->name);
    fprintf(output_file, "\timul r10, %d\n", row_size);
    fprintf(output_file, "\tlea r11, [rel __compiler_slots_%s]\n\tadd r11, r10\n", func->name);
    fprintf(output_file, "\tmov rdi, r11\n\txor eax, eax\n\tmov ecx, %d\n\trep stosb\n", row_size);

    for (i = 0; i < func->n_params; i++) {
        type_symbol_table_entry *param = sym_find(func->params[i].name, func->tsl);
        int argument_offset = 8 + 8 * (func->n_params - 1 - i);
        if (param != NULL) {
            fprintf(output_file, "\tmov rax, [rsp + %d]\n", argument_offset);
            fprintf(output_file, "\tmov [r11 + %d], rax\n", param->slot * ACTIVATION_SLOT_SIZE);
        }
    }
}

void gen_function_end(char *function_name, char *label) {
    fprintf(output_file, "%s:\n\tdec qword [rel __compiler_depth_%s]\n\tret\n", label, function_name);
}

void gen_return_value(char *return_label) {
    fprintf(output_file, "\tpop rax\n\tjmp %s\n", return_label);
}

/**
 * @brief Gera o retorno da funcao para o chamador
 */
void gen_jr(void) {
    fprintf(output_file, "\t;retorno da funcao\n");
    fprintf(output_file, "\tret\n");
}

/**
 * @brief Funcao que gera codigo de montagem para armazenamento de NUMERAL
 * 
 * @param num_string 
 */
void genNum(char num_string[MAX_TOKEN]) {
    fprintf(output_file, "\t; Armazenamento de numero\n");
    fprintf(output_file, "\tmov rax,%s\n", num_string);
    fprintf(output_file, "\tpush rax\n");
}

/**
 * @brief Funcao que gera um preambulo que permite o uso das funcoes do C (scanf e printf)
 * 
 */
void gen_preambule(void) {
    fprintf(output_file, ";UFMT-Compiladores\n");
    fprintf(output_file, ";Prof. Ivairton\n");
    fprintf(output_file, ";Procedimento para geracao do executavel apos compilacao (em Linux):\n");
    fprintf(output_file, ";(1) compilacao do Assembly com nasm: $ nasm -f elf64 <nome_do_arquivo>\n");
    fprintf(output_file, ";(2) likedicao: $ ld -m elf_x86_64 <nome_arquivo_objeto>\n\n");
    fprintf(output_file, "extern printf\n");
    fprintf(output_file, "extern scanf\n");
}

/**
 * @brief Funcao que gera codigo da secao de dados (declaracao de variaveis).
 */
void gen_data_section(void) {
    int i, n;
    
    fprintf(output_file, "section .data\n");

    // emite strings de formato fixo usadas pelo gerador original
    fprintf(output_file, "fmtstr0  db  \"%%d\",0\n");
    fprintf(output_file, "fmtstr1  db  \"%%s\",0\n");

    // processa cada simbolo da tabela e gera um ponteiro para cada variavel na memoria
    n = global_symbol_table_variables.n_variables;
    for (i = 0; i < n; i++) {
       fprintf(output_file, "%s  ", global_symbol_table_variables.variable[i].name);
       
       switch(global_symbol_table_variables.variable[i].type) { //Por enquanto gera endereco zero
           case INT:
               fprintf(output_file, "dd  0\n");
               break;
            case FLOAT:
                fprintf(output_file, "dd 0.0\n");
                break;
            case CHAR:
                fprintf(output_file, "db  0\n");
               break;
           case STRING:
               fprintf(output_file, "times %d db 0\n", MAX_CHAR);
               break;
           default:
               fprintf(output_file, "[ERRO] Tipo desconhecido.\n");       
               break;           
       }
    }

}

void gen_activation_data(void) {
    int i;

    fprintf(output_file, "\nsection .text\n__compiler_activation_overflow:\n");
    fprintf(output_file, "\tmov eax, 60\n\tmov edi, 127\n\tsyscall\n");
    fprintf(output_file, "\nsection .bss\n");
    for (i = 0; i < symbol_table_func.n_funcs; i++) {
        type_symbol_table_func_entry *func = &symbol_table_func.funcs[i];
        int row_size;
        if (func->tsl == NULL) continue;
        row_size = activation_row_size(func->tsl);
        fprintf(output_file, "__compiler_depth_%s: resq 1\n", func->name);
        fprintf(output_file, "__compiler_slots_%s: resb %d\n",
                func->name, MAX_ACTIVATION_DEPTH * row_size);
    }
}

static void gen_string_literal(const char *value) {
    const unsigned char *p = (const unsigned char *)value;
    fprintf(output_file, "db \"");
    while (*p != '\0') {
        if (*p >= 32 && *p <= 126 && *p != '"') {
            fputc(*p, output_file);
        } else {
            fprintf(output_file, "\", %u, \"", (unsigned int)*p);
        }
        p++;
    }
    fprintf(output_file, "\", 0\n");
}

void gen_string_literals(void) {
    int i;
    if (symbol_table_string.n_strings == 0) return;

    fprintf(output_file, "\nsection .data\n");
    for (i = 0; i < symbol_table_string.n_strings; i++) {
        fprintf(output_file, "%s: ", symbol_table_string.string[i].name);
        gen_string_literal(symbol_table_string.string[i].value);
    }
}

/**
 * @brief Funcao que gera a marcacao do inicio da secao de codigo
 * 
 */
void gen_preambule_code(void) {
    fprintf(output_file, "\nsection .text\n");
    fprintf(output_file, "global _start\n");
    fprintf(output_file, "_start:\n");
    fprintf(output_file, "\tcall label_func_main\n");

    gen_epilog_code();
}

/**
 * @brief Funcao que encerra o codigo inserindo comandos de fechamento
 * 
 */
void gen_epilog_code(void) {
    /* Linux x86-64: o retorno de main vira o codigo de saida. */
    fprintf(output_file, "\tmov rdi, rax\n");
    fprintf(output_file, "\tmov eax, 60\n");
    fprintf(output_file, "\tsyscall\n");
}


/**
 * @brief Funcao que gera automaticamente um novo nome para um label
 * @param string name
 */
void gen_label_name( char *name ) {
    char str_name[MAX_CHAR];
    char conv_value[16];
    static int nlabels=0;

    sprintf(conv_value, "%d", nlabels);
    strcpy(str_name, "label");
    strcat(str_name, conv_value);
    strcpy(name, str_name);
    nlabels++;
}


/**
 * @brief Funcao que registra no codigo um label
 * @param string label 
 */
void gen_label( char *label ) {
    fprintf(output_file, "%s:\n", label); 
}

/**
 * @brief Funcao que gera um jump condicional
 * @param string label
 */
void gen_cond_jump(char *label) {
    fprintf(output_file, "\t;jump condicional\n");
    fprintf(output_file, "\tpop rax\n");
    fprintf(output_file, "\tcmp rax, 0\n");
    fprintf(output_file, "\tjz %s\n", label);
}


/**
 * @brief Funcao que gera um jump incondicional
 * @param string label
 */
void gen_incond_jump(char *label) {
    fprintf(output_file, "\t;jump incondicional\n");
    fprintf(output_file, "\tjmp %s\n", label);
}


/**
 * @brief Funcao que gera codigo a partir do processamento da expressao logica
 * 
 * @param oper 
 */
void gen_bool(int oper) {
    char bool_label_name[MAX_CHAR];
    
    fprintf(output_file, "\t; Aplica operador booleano/exp.logica\n");
    fprintf(output_file, "\tpop rbx\n"); // Lado direito
    fprintf(output_file, "\tpop rax\n"); // Lado esquerdo 
    
    gen_bool_label_name(bool_label_name);
    
    fprintf(output_file, "\tmov rcx, 1\n");
    fprintf(output_file, "\tcmp rax, rbx\n"); 
    
    switch (oper) {
        case EQUAL:
            fprintf(output_file, "\tje %s\n", bool_label_name);
            break;
        case NE:
            fprintf(output_file, "\tjne %s\n", bool_label_name);
            break;
        case LT:
            fprintf(output_file, "\tjl %s\n", bool_label_name);
            break;
        case GT:
            fprintf(output_file, "\tjg %s\n", bool_label_name);
            break;
        case LE:
            fprintf(output_file, "\tjle %s\n", bool_label_name);
            break;
        case GE:
            fprintf(output_file, "\tjge %s\n", bool_label_name);
            break;
        default:
            printf("[ERRO] operador booleano nao suportado.\n");
            break;
    }
    
    fprintf(output_file, "\tmov rcx, 0\n");
    gen_label(bool_label_name); // Imprime o label do salto 
    fprintf(output_file, "\tmov rax, rcx\n");
    fprintf(output_file, "\tpush rax\n");
}

void gen_bool_label_name(char *name) {
    char str_name[MAX_CHAR];
    char conv_value[16];
    static int nbool_labels = 0;
    sprintf(conv_value, "%d", nbool_labels);
    
    strcpy(str_name, "label_bool"); 
    strcat(str_name, conv_value);
    strcpy(name, str_name);
    nbool_labels++;
}


/**
 * @brief Gera codigo para atribuir um valor calculado na expressao (no topo da pilha) a variavel
 */
void gen_assign_var(char *id) {
    int is_local;
    type_symbol_table_entry *sym = resolve_symbol(id, &is_local);
    fprintf(output_file, "\t; Atribuicao de valor em variavel\n");
    fprintf(output_file, "\tpop rax\n");
    if (is_local) {
        gen_activation_base(current_scope->activation_name);
        if (sym->type == CHAR)
            fprintf(output_file, "\tmov byte [r11 + %d], al\n", sym->slot * ACTIVATION_SLOT_SIZE);
        else
            fprintf(output_file, "\tmov dword [r11 + %d], eax\n", sym->slot * ACTIVATION_SLOT_SIZE);
    } else if (sym != NULL && sym->type == CHAR) {
        fprintf(output_file, "\tmov byte [rel %s], al\n", id);
    } else {
        fprintf(output_file, "\tmov dword [rel %s], eax\n", id);
    }
}

/**
 * @brief Empilha o valor da variavel para contas e comparacoes
 */
void gen_push_var(char *id) {
    int is_local;
    type_symbol_table_entry *sym = resolve_symbol(id, &is_local);
    fprintf(output_file, "\t; Empilha variavel %s\n", id);
    if (is_local) {
        gen_activation_base(current_scope->activation_name);
        fprintf(output_file, "\tmov eax, dword [r11 + %d]\n", sym->slot * ACTIVATION_SLOT_SIZE);
    } else {
        fprintf(output_file, "\tmov eax, dword [rel %s]\n", id);
    }
    fprintf(output_file, "\tpush rax\n");
}



/**
 * @brief Empilha o valor de uma variavel CHAR (1 byte) estendido com zeros
 */
void gen_push_char(char *id) {
    int is_local;
    type_symbol_table_entry *sym = resolve_symbol(id, &is_local);
    fprintf(output_file, "\t; Empilha variavel char %s\n", id);
    if (is_local) {
        gen_activation_base(current_scope->activation_name);
        fprintf(output_file, "\tmovzx eax, byte [r11 + %d]\n", sym->slot * ACTIVATION_SLOT_SIZE);
    } else {
        fprintf(output_file, "\tmovzx eax, byte [rel %s]\n", id);
    }
    fprintf(output_file, "\tpush rax\n");
}

// Emissao de instrucoes de Atribuicao no arquivo NASM (.asm)
void genAssignInt(char *id, char *value) {
    int is_local;
    type_symbol_table_entry *sym = resolve_symbol(id, &is_local);
    if (is_local) {
        gen_activation_base(current_scope->activation_name);
        fprintf(output_file, "\tmov dword [r11 + %d], %s\n", sym->slot * ACTIVATION_SLOT_SIZE, value);
    } else {
        fprintf(output_file, "\tmov dword [rel %s], %s\n", id, value);
    }
}

void genAssignFloat(char *id, char *value) {
    int is_local;
    type_symbol_table_entry *sym = resolve_symbol(id, &is_local);
    if (is_local) {
        gen_activation_base(current_scope->activation_name);
        fprintf(output_file, "\tmov dword [r11 + %d], __float32__(%s)\n", sym->slot * ACTIVATION_SLOT_SIZE, value);
    } else {
        fprintf(output_file, "\tmov dword [rel %s], __float32__(%s)\n", id, value);
    }
}

void genAssignChar(char *id, char *value) {
    int is_local;
    type_symbol_table_entry *sym = resolve_symbol(id, &is_local);
    if (is_local) {
        gen_activation_base(current_scope->activation_name);
        fprintf(output_file, "\tmov byte [r11 + %d], %u\n", sym->slot * ACTIVATION_SLOT_SIZE,
                (unsigned int)(unsigned char)value[0]);
    } else {
        fprintf(output_file, "\tmov byte [rel %s], %u\n", id,
                (unsigned int)(unsigned char)value[0]);
    }
}

void genAssignString(char *id, type_symbol_table_string_entry *value) {
    int is_local;
    type_symbol_table_entry *sym = resolve_symbol(id, &is_local);
    if (value == NULL) return;
    fprintf(output_file, "\t; Copia literal para string %s\n", id);
    if (is_local) {
        gen_activation_base(current_scope->activation_name);
        fprintf(output_file, "\tlea rdi, [r11 + %d]\n", sym->slot * ACTIVATION_SLOT_SIZE);
    } else {
        fprintf(output_file, "\tlea rdi, [rel %s]\n", id);
    }
    fprintf(output_file, "\tlea rsi, [rel %s]\n", value->name);
    fprintf(output_file, "\tmov ecx, %lu\n", (unsigned long)strlen(value->value) + 1);
    fprintf(output_file, "\trep movsb\n");
}

/**
 * @brief Gera codigo para o comando READ
 * 
 * @param lexeme_of_id nome do identificador
 */
void gen_read(char *lexeme_of_id, int type) {
    char label[MAX_CHAR];
    fprintf(output_file, "\n\t; Le valor para %s\n", lexeme_of_id);
    gen_symbol_address(lexeme_of_id, "rsi");
    fprintf(output_file, "\txor edi, edi\n");
    if (type == STRING)
        fprintf(output_file, "\tmov edx, %d\n", MAX_CHAR - 1);
    else
        fprintf(output_file, "\tmov edx, %d\n", type == CHAR ? 1 : 4);
    fprintf(output_file, "\txor eax, eax\n\tsyscall\n");
    if (type == STRING) {
        gen_label_name(label);
        fprintf(output_file, "\ttest rax, rax\n\tjs %s\n", label);
        fprintf(output_file, "\tmov byte [rsi + rax], 0\n");
        gen_label(label);
    }
}

/**
 * @brief Gera codigo para o comando WRITE
 * 
 * @param lexeme_of_id nome do identificador
 */
void gen_write(char *lexeme_of_id, int type) {
    char loop_label[MAX_CHAR], done_label[MAX_CHAR];
    fprintf(output_file, "\n\t; Escreve valor de %s\n", lexeme_of_id);
    gen_symbol_address(lexeme_of_id, "rsi");
    fprintf(output_file, "\tmov edi, 1\n");
    if (type == STRING) {
        gen_label_name(loop_label);
        gen_label_name(done_label);
        fprintf(output_file, "\tmov rdx, rsi\n\tlea rcx, [rsi + %d]\n", MAX_CHAR);
        gen_label(loop_label);
        fprintf(output_file, "\tcmp rdx, rcx\n\tjae %s\n", done_label);
        fprintf(output_file, "\tcmp byte [rdx], 0\n\tje %s\n\tinc rdx\n\tjmp %s\n", done_label, loop_label);
        gen_label(done_label);
        fprintf(output_file, "\tsub rdx, rsi\n\tmov eax, 1\n\tsyscall\n");
    } else {
        fprintf(output_file, "\tmov edx, %d\n\tmov eax, 1\n\tsyscall\n", type == CHAR ? 1 : 4);
    }
}
