# C Minor Compiler - Full Stage Trace Evidence

## 1. Source Program (`tests/trace_sample.cm`)
```c
int fact(int n);

int main(void) {
    int sum = 0;
    for (int i = 1; i <= 4; i = i + 1) {
        sum = sum + fact(i);
    }
    if (sum != 33) return 1;
    return 0;
}

int fact(int n) {
    if (n <= 1) return 1;
    return n * fact(n - 1);
}
```

## 2. Tokens (`--dump-tokens`)
```text
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:1:1	KW_INT	int
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:1:5	IDENT	fact
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:1:9	LPAREN	(
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:1:10	KW_INT	int
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:1:14	IDENT	n
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:1:15	RPAREN	)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:1:16	SEMI	;
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:3:1	KW_INT	int
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:3:5	IDENT	main
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:3:9	LPAREN	(
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:3:10	KW_VOID	void
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:3:14	RPAREN	)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:3:16	LBRACE	{
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:4:5	KW_INT	int
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:4:9	IDENT	sum
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:4:13	ASSIGN	=
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:4:15	INT_LIT	0
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:4:16	SEMI	;
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:5	KW_FOR	for
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:9	LPAREN	(
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:10	KW_INT	int
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:14	IDENT	i
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:16	ASSIGN	=
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:18	INT_LIT	1
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:19	SEMI	;
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:21	IDENT	i
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:23	LE	<=
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:26	INT_LIT	4
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:27	SEMI	;
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:29	IDENT	i
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:31	ASSIGN	=
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:33	IDENT	i
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:35	PLUS	+
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:37	INT_LIT	1
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:38	RPAREN	)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:40	LBRACE	{
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:9	IDENT	sum
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:13	ASSIGN	=
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:15	IDENT	sum
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:19	PLUS	+
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:21	IDENT	fact
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:25	LPAREN	(
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:26	IDENT	i
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:27	RPAREN	)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:28	SEMI	;
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:7:5	RBRACE	}
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:8:5	KW_IF	if
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:8:8	LPAREN	(
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:8:9	IDENT	sum
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:8:13	NE	!=
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:8:16	INT_LIT	33
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:8:18	RPAREN	)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:8:20	KW_RETURN	return
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:8:27	INT_LIT	1
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:8:28	SEMI	;
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:9:5	KW_RETURN	return
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:9:12	INT_LIT	0
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:9:13	SEMI	;
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:10:1	RBRACE	}
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:12:1	KW_INT	int
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:12:5	IDENT	fact
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:12:9	LPAREN	(
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:12:10	KW_INT	int
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:12:14	IDENT	n
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:12:15	RPAREN	)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:12:17	LBRACE	{
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:13:5	KW_IF	if
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:13:8	LPAREN	(
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:13:9	IDENT	n
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:13:11	LE	<=
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:13:14	INT_LIT	1
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:13:15	RPAREN	)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:13:17	KW_RETURN	return
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:13:24	INT_LIT	1
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:13:25	SEMI	;
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:5	KW_RETURN	return
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:12	IDENT	n
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:14	STAR	*
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:16	IDENT	fact
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:20	LPAREN	(
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:21	IDENT	n
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:23	MINUS	-
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:25	INT_LIT	1
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:26	RPAREN	)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:27	SEMI	;
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:15:1	RBRACE	}
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:16:1	EOF	<EOF>
```

## 3. AST (`--dump-ast`)
```text
Program
  FuncProto(int fact(int n)) @1:1
  FuncDef(int main(void)) @3:1
    Block @3:16
      LocalDecl(int sum) @4:5
        IntLit(0) @4:15
      For @5:5
        Init:
          LocalDecl(int i) @5:10
            IntLit(1) @5:18
        Cond:
          Binary(<=) @5:23
            Var(i) @5:21
            IntLit(4) @5:26
        Update:
          Assign(=) @5:31
            Var(i) @5:29
            Binary(+) @5:35
              Var(i) @5:33
              IntLit(1) @5:37
        Body:
          Block @5:40
            ExprStmt @6:9
              Assign(=) @6:13
                Var(sum) @6:9
                Binary(+) @6:19
                  Var(sum) @6:15
                  Call(fact) @6:21
                    Var(i) @6:26
      If @8:5
        Cond:
          Binary(!=) @8:13
            Var(sum) @8:9
            IntLit(33) @8:16
        Then:
          Return @8:20
            IntLit(1) @8:27
      Return @9:5
        IntLit(0) @9:12
  FuncDef(int fact(int n)) @12:1
    Block @12:17
      If @13:5
        Cond:
          Binary(<=) @13:11
            Var(n) @13:9
            IntLit(1) @13:14
        Then:
          Return @13:17
            IntLit(1) @13:24
      Return @14:5
        Binary(*) @14:14
          Var(n) @14:12
          Call(fact) @14:16
            Binary(-) @14:23
              Var(n) @14:21
              IntLit(1) @14:25
```

## 4. Symbol Table (`--dump-symbols`)
```text
=== Scopes ===
scope#0 parent=-1 kind=file label=file @1:1
scope#1 parent=0 kind=func label=main @3:1
scope#2 parent=1 kind=for label=for @5:5
scope#3 parent=2 kind=block label=block @5:40
scope#4 parent=0 kind=func label=fact @12:1

=== Symbols ===
sym#0 kind=func name=fact scope=0 sig=int(int) defined=yes @/Users/tusarray/cminor-compiler/tests/trace_sample.cm:1:1
sym#1 kind=func name=main scope=0 sig=int(void) defined=yes @/Users/tusarray/cminor-compiler/tests/trace_sample.cm:3:1
sym#2 kind=local name=sum scope=1 type=int @/Users/tusarray/cminor-compiler/tests/trace_sample.cm:4:5
sym#3 kind=local name=i scope=2 type=int @/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:10
sym#4 kind=param name=n scope=4 type=int @/Users/tusarray/cminor-compiler/tests/trace_sample.cm:12:14

=== Resolutions ===
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:21	var	-> sym#3 (i, local @5:10)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:29	assign_target	-> sym#3 (i, local @5:10)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:5:33	var	-> sym#3 (i, local @5:10)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:9	assign_target	-> sym#2 (sum, local @4:5)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:15	var	-> sym#2 (sum, local @4:5)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:21	call	-> sym#0 (fact, func @1:1)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:6:26	var	-> sym#3 (i, local @5:10)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:8:9	var	-> sym#2 (sum, local @4:5)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:13:9	var	-> sym#4 (n, param @12:14)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:12	var	-> sym#4 (n, param @12:14)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:16	call	-> sym#0 (fact, func @1:1)
/Users/tusarray/cminor-compiler/tests/trace_sample.cm:14:21	var	-> sym#4 (n, param @12:14)
```

## 5. Student IR (`--dump-ir`)
```text
func int main(void)
  locals: v2(sum) v3(i)
  t0 = const 0
  store v2(sum), t0
  t1 = const 1
  store v3(i), t1
L0:
  t2 = load v3(i)
  t3 = const 4
  t4 = cmple t2, t3
  ifz t4 goto L2
  t5 = load v2(sum)
  t6 = load v3(i)
  t7 = call fact(t6)
  t8 = add t5, t7
  store v2(sum), t8
L1:
  t9 = load v3(i)
  t10 = const 1
  t11 = add t9, t10
  store v3(i), t11
  goto L0
L2:
  t12 = load v2(sum)
  t13 = const 33
  t14 = cmpne t12, t13
  ifz t14 goto L3
  t15 = const 1
  ret t15
L3:
  t16 = const 0
  ret t16
endfunc

func int fact(v4(n))
  t0 = load v4(n)
  t1 = const 1
  t2 = cmple t0, t1
  ifz t2 goto L0
  t3 = const 1
  ret t3
L0:
  t4 = load v4(n)
  t5 = load v4(n)
  t6 = const 1
  t7 = sub t5, t6
  t8 = call fact(t7)
  t9 = mul t4, t8
  ret t9
endfunc

```

## 6. QBE Backend IL (`--emit-backend-ir`)
```text
export function w $main() {
@start
    %v_2 =l alloc4 4
    %v_3 =l alloc4 4
    %ts_0 =l alloc4 4
    %ts_1 =l alloc4 4
    %ts_2 =l alloc4 4
    %ts_3 =l alloc4 4
    %ts_4 =l alloc4 4
    %ts_5 =l alloc4 4
    %ts_6 =l alloc4 4
    %ts_7 =l alloc4 4
    %ts_8 =l alloc4 4
    %ts_9 =l alloc4 4
    %ts_10 =l alloc4 4
    %ts_11 =l alloc4 4
    %ts_12 =l alloc4 4
    %ts_13 =l alloc4 4
    %ts_14 =l alloc4 4
    %ts_15 =l alloc4 4
    %ts_16 =l alloc4 4
    %r0 =w copy 0
    storew %r0, %ts_0
    %r1 =w loadw %ts_0
    storew %r1, %v_2
    %r2 =w copy 1
    storew %r2, %ts_1
    %r3 =w loadw %ts_1
    storew %r3, %v_3
    jmp @L0
@L0
    %r4 =w loadw %v_3
    storew %r4, %ts_2
    %r5 =w copy 4
    storew %r5, %ts_3
    %r6 =w loadw %ts_2
    %r7 =w loadw %ts_3
    %r8 =w cslew %r6, %r7
    storew %r8, %ts_4
    %r9 =w loadw %ts_4
    jnz %r9, @fall_0, @L2
@fall_0
    %r10 =w loadw %v_2
    storew %r10, %ts_5
    %r11 =w loadw %v_3
    storew %r11, %ts_6
    %r12 =w loadw %ts_6
    %r13 =w call $fact(w %r12)
    storew %r13, %ts_7
    %r14 =w loadw %ts_5
    %r15 =w loadw %ts_7
    %r16 =w add %r14, %r15
    storew %r16, %ts_8
    %r17 =w loadw %ts_8
    storew %r17, %v_2
    jmp @L1
@L1
    %r18 =w loadw %v_3
    storew %r18, %ts_9
    %r19 =w copy 1
    storew %r19, %ts_10
    %r20 =w loadw %ts_9
    %r21 =w loadw %ts_10
    %r22 =w add %r20, %r21
    storew %r22, %ts_11
    %r23 =w loadw %ts_11
    storew %r23, %v_3
    jmp @L0
@L2
    %r24 =w loadw %v_2
    storew %r24, %ts_12
    %r25 =w copy 33
    storew %r25, %ts_13
    %r26 =w loadw %ts_12
    %r27 =w loadw %ts_13
    %r28 =w cnew %r26, %r27
    storew %r28, %ts_14
    %r29 =w loadw %ts_14
    jnz %r29, @fall_1, @L3
@fall_1
    %r30 =w copy 1
    storew %r30, %ts_15
    %r31 =w loadw %ts_15
    ret %r31
@L3
    %r32 =w copy 0
    storew %r32, %ts_16
    %r33 =w loadw %ts_16
    ret %r33
}

function w $fact(w %p_4) {
@start
    %v_4 =l alloc4 4
    storew %p_4, %v_4
    %ts_0 =l alloc4 4
    %ts_1 =l alloc4 4
    %ts_2 =l alloc4 4
    %ts_3 =l alloc4 4
    %ts_4 =l alloc4 4
    %ts_5 =l alloc4 4
    %ts_6 =l alloc4 4
    %ts_7 =l alloc4 4
    %ts_8 =l alloc4 4
    %ts_9 =l alloc4 4
    %r0 =w loadw %v_4
    storew %r0, %ts_0
    %r1 =w copy 1
    storew %r1, %ts_1
    %r2 =w loadw %ts_0
    %r3 =w loadw %ts_1
    %r4 =w cslew %r2, %r3
    storew %r4, %ts_2
    %r5 =w loadw %ts_2
    jnz %r5, @fall_0, @L0
@fall_0
    %r6 =w copy 1
    storew %r6, %ts_3
    %r7 =w loadw %ts_3
    ret %r7
@L0
    %r8 =w loadw %v_4
    storew %r8, %ts_4
    %r9 =w loadw %v_4
    storew %r9, %ts_5
    %r10 =w copy 1
    storew %r10, %ts_6
    %r11 =w loadw %ts_5
    %r12 =w loadw %ts_6
    %r13 =w sub %r11, %r12
    storew %r13, %ts_7
    %r14 =w loadw %ts_7
    %r15 =w call $fact(w %r14)
    storew %r15, %ts_8
    %r16 =w loadw %ts_4
    %r17 =w loadw %ts_8
    %r18 =w mul %r16, %r17
    storew %r18, %ts_9
    %r19 =w loadw %ts_9
    ret %r19
}

```

## 7. Generated Linux x86-64 Assembly (`.s`)
```asm
.text
.balign 16
.globl main
main:
	endbr64
	pushq %rbp
	movq %rsp, %rbp
	pushq %rbx
	pushq %r12
	movl $0, %ebx
	movl $1, %r12d
.p2align 4
.Lbb2:
	cmpl $4, %r12d
	jg .Lbb4
	movl %r12d, %edi
	callq fact
	addl %eax, %ebx
	addl $1, %r12d
	jmp .Lbb2
.Lbb4:
	cmpl $33, %ebx
	jnz .Lbb6
	movl $0, %eax
	jmp .Lbb7
.Lbb6:
	movl $1, %eax
.Lbb7:
	popq %r12
	popq %rbx
	leave
	ret
.type main, @function
.size main, .-main
/* end function main */

.text
.balign 16
fact:
	endbr64
	pushq %rbp
	movq %rsp, %rbp
	subq $8, %rsp
	pushq %rbx
	cmpl $1, %edi
	jle .Lbb10
	movl %edi, %ebx
	subl $1, %edi
	callq fact
	movl %ebx, %edi
	imull %edi, %eax
	jmp .Lbb11
.Lbb10:
	movl $1, %eax
.Lbb11:
	popq %rbx
	leave
	ret
.type fact, @function
.size fact, .-fact
/* end function fact */

.section .note.GNU-stack,"",@progbits
```

## 8. Representative Failure Diagnostics
```text
$ cminorcc bad_directive.cm (exit=1)
/tmp/bad_directive.cm:1:1: error[UNSUPPORTED_PREPROCESSING_DIRECTIVE]: preprocessing directives ('#') are not supported in C Minor

$ cminorcc bad_hex.cm (exit=1)
/tmp/bad_hex.cm:1:26: error[UNSUPPORTED_FEATURE]: unsupported numeric literal '0x10' in C Minor

$ cminorcc bad_break.cm (exit=1)
/tmp/bad_break.cm:1:18: error[CONTROL_FLOW_ERROR]: 'break' statement is only allowed inside a loop

$ cminorcc bad_return.cm (exit=1)
/tmp/bad_return.cm:1:1: error[RETURN_ERROR]: int function 'main' must end with a top-level 'return <expr>;' statement
```
