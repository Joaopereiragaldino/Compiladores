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
k  dd  0

section .text
global _start
_start:
	call label_func_main
	mov rdi, rax
	mov eax, 60
	syscall
label_func_main:
	mov r10, [rel __compiler_depth_main]
	cmp r10, 128
	jae __compiler_activation_overflow
	inc qword [rel __compiler_depth_main]
	imul r10, 32
	lea r11, [rel __compiler_slots_main]
	add r11, r10
	mov rdi, r11
	xor eax, eax
	mov ecx, 32
	rep stosb
	mov dword [rel k], 10
	; Armazenamento de numero
	mov rax,4
	push rax
	call label_func_fat
	add rsp, 8
	push rax
	; Atribuicao de valor em variavel
	pop rax
	mov r10, [rel __compiler_depth_main]
	dec r10
	imul r10, 32
	lea r11, [rel __compiler_slots_main]
	add r11, r10
	mov dword [r11 + 0], eax

	; Escreve valor de r
	mov r10, [rel __compiler_depth_main]
	dec r10
	imul r10, 32
	lea r11, [rel __compiler_slots_main]
	add r11, r10
	lea rsi, [r11 + 0]
	mov edi, 1
	mov edx, 4
	mov eax, 1
	syscall
	; Armazenamento de numero
	mov rax,0
	push rax
	pop rax
	jmp return_func_main
	xor eax, eax
return_func_main:
	dec qword [rel __compiler_depth_main]
	ret
label_func_fat:
	mov r10, [rel __compiler_depth_fat]
	cmp r10, 128
	jae __compiler_activation_overflow
	inc qword [rel __compiler_depth_fat]
	imul r10, 32
	lea r11, [rel __compiler_slots_fat]
	add r11, r10
	mov rdi, r11
	xor eax, eax
	mov ecx, 32
	rep stosb
	mov rax, [rsp + 8]
	mov [r11 + 0], rax
	; Empilha variavel n
	mov r10, [rel __compiler_depth_fat]
	dec r10
	imul r10, 32
	lea r11, [rel __compiler_slots_fat]
	add r11, r10
	mov eax, dword [r11 + 0]
	push rax
	; Armazenamento de numero
	mov rax,1
	push rax
	; Aplica operador booleano/exp.logica
	pop rbx
	pop rax
	mov rcx, 1
	cmp rax, rbx
	jle label_bool0
	mov rcx, 0
label_bool0:
	mov rax, rcx
	push rax
	;jump condicional
	pop rax
	cmp rax, 0
	jz label0
	; Armazenamento de numero
	mov rax,1
	push rax
	pop rax
	jmp return_func_fat
	;jump incondicional
	jmp label1
label0:
label1:
	; Empilha variavel n
	mov r10, [rel __compiler_depth_fat]
	dec r10
	imul r10, 32
	lea r11, [rel __compiler_slots_fat]
	add r11, r10
	mov eax, dword [r11 + 0]
	push rax
	; Empilha variavel n
	mov r10, [rel __compiler_depth_fat]
	dec r10
	imul r10, 32
	lea r11, [rel __compiler_slots_fat]
	add r11, r10
	mov eax, dword [r11 + 0]
	push rax
	; Armazenamento de numero
	mov rax,1
	push rax
	pop rbx
	pop rax
	sub rax,rbx
	push rax
	call label_func_fat
	add rsp, 8
	push rax
	pop rax
	pop rbx
	imul rax,rbx
	push rax
	pop rax
	jmp return_func_fat
	xor eax, eax
return_func_fat:
	dec qword [rel __compiler_depth_fat]
	ret

section .text
__compiler_activation_overflow:
	mov eax, 60
	mov edi, 127
	syscall

section .bss
__compiler_depth_fat: resq 1
__compiler_slots_fat: resb 4096
__compiler_depth_main: resq 1
__compiler_slots_main: resb 4096
