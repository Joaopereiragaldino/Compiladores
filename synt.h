#ifndef _SYNT_H_
#define _SYNT_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "struct_compiler.h"
#include "lex.h"
#include "gen.h"
#include "symbols.h"


// Prototipos
int match(int token_tag);
int program (void);
void func_codes(void);
int declarations(void);
int statements (void);
int declaration(void);
int statement(void);

int B(void);
int B_term(void);
int B_fact(void);
int boolOperator(int *operator);

int E(void);
int ER(void);
int T(void);
int TR(void);
int F(void);

int main(int argc, char *argv[]);

#endif //_SYNT_H_