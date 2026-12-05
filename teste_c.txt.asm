;UFMT-Compiladores
;Prof. Ivairton
;Procedimento para geracao do executavel apos compilacao (em Linux):
;(1) compilacao do Assembly com nasm: $ nasm -f elf64 <nome_do_arquivo>
;(2) likedicao: $ ld -m elf_x86_64 <nome_arquivo_objeto>

extern printf
extern scanf
section .data
fmtstr0  db  "%d",0
fmtstr1  db  "%s",0
i  dd  0
f  dd 0.0
c  db  0
s  db  "                " 
g  dd  0

	section .text
	global main,_start
main:
_start:
	mov dword [i], 0
	mov dword [f], __float32__(1.5)
	mov byte [c], 'A'
	; Atribuicao de string para s: Teste Compilador
	mov dword [g], 10

	;le valor para i
	mov edx,4
	mov ecx,i
	mov ebx,0
	mov eax,3
	int 0x80
	; Empilha variavel i
	mov eax, dword [i]
	push rax
	; Armazenamento de numero
	mov rax,10
	push rax
	; Aplica operador booleano/exp.logica
	pop rbx
	pop rax
	mov rcx, 1
	cmp rax, rbx
	jl label_bool0
	mov rcx, 0
label_bool0:
	mov rax, rcx
	push rax
	;jump condicional
	pop rax
	cmp rax, 0
	jz label0
	; Empilha variavel i
	mov eax, dword [i]
	push rax
	; Armazenamento de numero
	mov rax,1
	push rax
	pop rax
	pop rbx
	add rax,rbx
	push rax
	; Atribuicao de valor em variavel
	pop rax
	mov dword [i], eax
	;jump incondicional
	jmp label1
label0:
	mov dword [i], 0
label1:
label2:
	; Empilha variavel i
	mov eax, dword [i]
	push rax
	; Armazenamento de numero
	mov rax,0
	push rax
	; Aplica operador booleano/exp.logica
	pop rbx
	pop rax
	mov rcx, 1
	cmp rax, rbx
	jg label_bool1
	mov rcx, 0
label_bool1:
	mov rax, rcx
	push rax
	;jump condicional
	pop rax
	cmp rax, 0
	jz label3
	; Empilha variavel i
	mov eax, dword [i]
	push rax
	; Armazenamento de numero
	mov rax,1
	push rax
	pop rbx
	pop rax
	sub rax,rbx
	push rax
	; Atribuicao de valor em variavel
	pop rax
	mov dword [i], eax
	;jump incondicional
	jmp label2
label3:

	;encerra programa
	mov ebx,0
	mov eax,1
	int 0x80
label_func_calculo:
	; Empilha variavel i
	mov eax, dword [i]
	push rax
	; Empilha variavel g
	mov eax, dword [g]
	push rax
	pop rax
	pop rbx
	add rax,rbx
	push rax
	; Atribuicao de valor em variavel
	pop rax
	mov dword [resultado], eax
	;retorno da funcao
	ret
label_func_funcao:
	mov dword [i], 3
	mov dword [g], 10
	; Empilha variavel i
	mov eax, dword [i]
	push rax
	; Empilha variavel g
	mov eax, dword [g]
	push rax
	pop rax
	pop rbx
	add rax,rbx
	push rax
	; Atribuicao de valor em variavel
	pop rax
	mov dword [k], eax
	;retorno da funcao
	ret
