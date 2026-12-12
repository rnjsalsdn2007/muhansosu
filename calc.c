/*
 * calc.c - 무한 수 계산기 (Infinite Calculator)
 *
 * 빌드 : gcc -Wall -Wextra -std=c99 calc.c
 * 실행 : ./a.out < input
 *
 * 전체 흐름
 *   입력 문자열 --(1)토큰화--> 토큰 큐 --(2)후위 변환--> 후위 큐 --(3)계산--> 결과
 *
 * 파일 구성 (위에서 아래로 읽으면 됩니다)
 *   [PART 1] 무한 수 = 이중 연결 리스트
 *   [PART 2] 코어 유틸리티 : compare_abs / align_decimals / normalize
 *   [PART 3] 덧셈 · 뺄셈
 *   [PART 4] 곱셈 · 나눗셈 (덧셈 · 뺄셈 재사용)
 *   [PART 5] 토큰, 큐, 스택
 *   [PART 6] 토큰화 -> 후위 변환 -> 계산
 *   [PART 7] main
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifndef DIV_PRECISION
#define DIV_PRECISION 50   /* 나눗셈 결과는 소수점 아래 50자리까지 (이후 버림) */
#endif

/* malloc 실패 시 바로 종료하는 안전한 malloc */
static void *xmalloc(size_t size)
{
    void *p = malloc(size);
    if (p == NULL) {
        printf("Error : out of memory\n");
        exit(1);
    }
    return p;
}

/* ================================================================
 * [PART 1] 무한 수 = 이중 연결 리스트
 *
 *   123.45  ->  head [1]<->[2]<->[3]<->[4]<->[5] tail
 *               len = 5 (전체 자릿수), frac = 2 (뒤에서 2개가 소수부)
 * ================================================================ */
typedef struct Node {
    int digit;           /* 0 ~ 9 */
    struct Node *prev;   /* 왼쪽 (더 높은 자리) */
    struct Node *next;   /* 오른쪽 (더 낮은 자리) */
} Node;

typedef struct {
    int sign;    /* +1 또는 -1 */
    int len;     /* 전체 자릿수 */
    int frac;    /* 소수부 자릿수 */
    Node *head;  /* 가장 높은 자리 */
    Node *tail;  /* 가장 낮은 자리 */
} BigNum;

BigNum *new_num(void)
{
    BigNum *n = (BigNum *)xmalloc(sizeof(BigNum));
    n->sign = 1;
    n->len = 0;
    n->frac = 0;
    n->head = NULL;
    n->tail = NULL;
    return n;
}

void free_num(BigNum *n)
{
    Node *p, *next;
    if (n == NULL) return;
    for (p = n->head; p != NULL; p = next) {
        next = p->next;      /* free 하기 전에 다음 주소를 저장해 둔다 */
        free(p);
    }
    free(n);
}

/* 맨 앞(head)에 숫자 추가 */
void push_front(BigNum *n, int d)
{
    Node *p = (Node *)xmalloc(sizeof(Node));
    p->digit = d;
    p->prev = NULL;
    p->next = n->head;
    if (n->head != NULL) n->head->prev = p;
    else n->tail = p;                 /* 빈 리스트였다면 tail 도 p */
    n->head = p;
    n->len++;
}

/* 맨 뒤(tail)에 숫자 추가 */
void push_back(BigNum *n, int d)
{
    Node *p = (Node *)xmalloc(sizeof(Node));
    p->digit = d;
    p->next = NULL;
    p->prev = n->tail;
    if (n->tail != NULL) n->tail->next = p;
    else n->head = p;
    n->tail = p;
    n->len++;
}

/* 맨 앞 노드 삭제 */
void pop_front(BigNum *n)
{
    Node *p = n->head;
    n->head = p->next;
    if (n->head != NULL) n->head->prev = NULL;
    else n->tail = NULL;
    free(p);
    n->len--;
}

/* 맨 뒤 노드 삭제 : prev 가 있어서 끝까지 순회할 필요가 없다 */
void pop_back(BigNum *n)
{
    Node *p = n->tail;
    n->tail = p->prev;
    if (n->tail != NULL) n->tail->next = NULL;
    else n->head = NULL;
    free(p);
    n->len--;
}

int is_zero(BigNum *n)
{
    Node *p;
    for (p = n->head; p != NULL; p = p->next)
        if (p->digit != 0) return 0;
    return 1;
}

/* 문자열 "123.45" -> BigNum (형식 검사는 토큰화 단계에서 이미 끝남) */
void normalize(BigNum *n);

BigNum *num_from_string(const char *s)
{
    BigNum *n = new_num();
    int after_dot = 0;
    for (; *s != '\0'; s++) {
        if (*s == '.') {
            after_dot = 1;
        } else {
            push_back(n, *s - '0');
            if (after_dot) n->frac++;
        }
    }
    normalize(n);   /* "007.50" -> "7.5" */
    return n;
}

/* head -> tail 순서로 출력, 정수부를 다 찍으면 '.' */
void print_num(BigNum *n)
{
    Node *p;
    int i = 0;
    int int_len = n->len - n->frac;
    if (n->sign < 0) putchar('-');
    for (p = n->head; p != NULL; p = p->next, i++) {
        if (i == int_len) putchar('.');
        putchar('0' + p->digit);
    }
}

/* ================================================================
 * [PART 2] 코어 유틸리티
 * ================================================================ */

/*
 * 절댓값 비교 : |a| > |b| 이면 1, 같으면 0, 작으면 -1
 *   1) 정수부 길이가 길면 더 크다
 *   2) 길이가 같으면 head 부터 한 자리씩 비교
 */
int compare_abs(BigNum *a, BigNum *b)
{
    int a_int = a->len - a->frac;
    int b_int = b->len - b->frac;
    Node *pa = a->head, *pb = b->head;

    if (a_int != b_int) return (a_int > b_int) ? 1 : -1;

    while (pa != NULL && pb != NULL) {
        if (pa->digit != pb->digit) return (pa->digit > pb->digit) ? 1 : -1;
        pa = pa->next;
        pb = pb->next;
    }
    /* 한쪽 소수부가 더 길 때 : 남은 자리에 0 이 아닌 수가 있으면 그쪽이 크다 */
    for (; pa != NULL; pa = pa->next) if (pa->digit != 0) return 1;
    for (; pb != NULL; pb = pb->next) if (pb->digit != 0) return -1;
    return 0;
}

/* 소수부 자릿수 맞추기 : 1.5 + 2.25  ->  1.50 + 2.25 */
void align_decimals(BigNum *a, BigNum *b)
{
    while (a->frac < b->frac) { push_back(a, 0); a->frac++; }
    while (b->frac < a->frac) { push_back(b, 0); b->frac++; }
}

/*
 * 정리하기
 *   정수부가 비면 0 추가 : .5 -> 0.5
 *   소수 끝의 0 제거   : 1.500 -> 1.5,   2.0 -> 2
 *   정수 앞의 0 제거   : 007 -> 7
 *   0 의 부호는 + 로
 */
void normalize(BigNum *n)
{
    while (n->len - n->frac < 1) push_front(n, 0);
    while (n->frac > 0 && n->tail->digit == 0) { pop_back(n); n->frac--; }
    while (n->len - n->frac > 1 && n->head->digit == 0) pop_front(n);
    if (is_zero(n)) n->sign = 1;
}

/* ================================================================
 * [PART 3] 덧셈 · 뺄셈  (모든 연산의 기초)
 * ================================================================ */

/* |a| + |b|  : tail 에서 head 쪽으로 가며 올림(carry) 처리 */
BigNum *abs_add(BigNum *a, BigNum *b)
{
    BigNum *r = new_num();
    Node *pa = a->tail, *pb = b->tail;
    int carry = 0, sum;

    while (pa != NULL || pb != NULL || carry != 0) {
        sum = carry;
        if (pa != NULL) { sum += pa->digit; pa = pa->prev; }
        if (pb != NULL) { sum += pb->digit; pb = pb->prev; }
        push_front(r, sum % 10);   /* 일의 자리는 결과에 */
        carry = sum / 10;          /* 십의 자리는 다음 자리로 올림 */
    }
    r->frac = a->frac;
    return r;
}

/* |a| - |b|  (|a| >= |b| 일 때만) : tail 에서 head 쪽으로 가며 빌림(borrow) 처리 */
BigNum *abs_sub(BigNum *a, BigNum *b)
{
    BigNum *r = new_num();
    Node *pa = a->tail, *pb = b->tail;
    int borrow = 0, diff;

    while (pa != NULL) {
        diff = pa->digit - borrow;
        if (pb != NULL) { diff -= pb->digit; pb = pb->prev; }
        if (diff < 0) { diff += 10; borrow = 1; }   /* 윗자리에서 10 빌려옴 */
        else borrow = 0;
        push_front(r, diff);
        pa = pa->prev;
    }
    r->frac = a->frac;
    return r;
}

/*
 * 부호까지 고려한 덧셈
 *   부호 같음 : |a| + |b|, 부호는 그대로       ( 3 +  5 =  8,  -3 + -5 = -8)
 *   부호 다름 : 큰 쪽 - 작은 쪽, 큰 쪽 부호    ( 3 + -5 = -2,  -3 +  5 =  2)
 */
BigNum *bn_add(BigNum *a, BigNum *b)
{
    BigNum *r;
    align_decimals(a, b);

    if (a->sign == b->sign) {
        r = abs_add(a, b);
        r->sign = a->sign;
    } else if (compare_abs(a, b) >= 0) {
        r = abs_sub(a, b);
        r->sign = a->sign;
    } else {
        r = abs_sub(b, a);
        r->sign = b->sign;
    }
    normalize(a);   /* align 때 붙인 0 을 다시 정리 */
    normalize(b);
    normalize(r);
    return r;
}

/* 뺄셈 = 부호를 뒤집은 덧셈 :  a - b = a + (-b) */
BigNum *bn_sub(BigNum *a, BigNum *b)
{
    BigNum *r;
    int original = b->sign;
    b->sign = -original;
    r = bn_add(a, b);
    b->sign = original;   /* b 를 원래대로 돌려놓는다 */
    return r;
}

/* ================================================================
 * [PART 4] 곱셈 · 나눗셈  (덧셈 · 뺄셈을 재사용)
 * ================================================================ */

/* |a| x (한 자리 수 d), 소수점은 무시하고 정수처럼 계산 */
BigNum *mul_one_digit(BigNum *a, int d)
{
    BigNum *r = new_num();
    Node *p = a->tail;
    int carry = 0, x;

    while (p != NULL || carry != 0) {
        x = carry;
        if (p != NULL) { x += p->digit * d; p = p->prev; }
        push_front(r, x % 10);
        carry = x / 10;
    }
    return r;
}

/*
 * 곱셈 : 초등학교 세로 곱셈과 같다
 *       123
 *     x  45
 *     -----
 *       615   <- 123 x 5
 *      4920   <- 123 x 4 뒤에 0 하나 (자리 이동)
 *     -----
 *      5535   <- bn_add 로 더하기
 * 소수점 : 12.3 x 4.5 -> 123 x 45 = 5535, 소수 자릿수 1+1 = 2 -> 55.35
 */
BigNum *bn_mul(BigNum *a, BigNum *b)
{
    BigNum *sum = new_num();
    BigNum *part, *tmp;
    Node *pb;
    int shift = 0, i;

    push_back(sum, 0);   /* sum = 0 에서 시작 */

    for (pb = b->tail; pb != NULL; pb = pb->prev, shift++) {
        part = mul_one_digit(a, pb->digit);
        for (i = 0; i < shift; i++) push_back(part, 0);   /* 자리 이동 */

        tmp = bn_add(sum, part);    /* 덧셈 재사용 */
        free_num(sum);
        free_num(part);             /* 부분곱은 바로 해제 */
        sum = tmp;
    }

    sum->frac = a->frac + b->frac;
    sum->sign = a->sign * b->sign;
    normalize(sum);
    return sum;
}

/*
 * 나눗셈 : 초등학교 긴 나눗셈과 같다 (b == 0 이면 NULL)
 *
 * 1) 소수점 없애기 : 1.2 / 0.03 = 120 / 3  (양쪽에 같은 10의 거듭제곱을 곱함)
 *       N = a 의 숫자들 + 0 을 (b 소수 자릿수)개
 *       D = b 의 숫자들 + 0 을 (a 소수 자릿수)개
 * 2) N 뒤에 0 을 50개 더 붙여 소수점 아래 50자리까지 구한다.
 * 3) 배수표 만들기 : D x 1, D x 2, ..., D x 9 를 bn_add 로 미리 만들어 둔다.
 *       (D x k = D x (k-1) + D,  덧셈 재사용)
 * 4) N 의 숫자를 하나씩 내려오며
 *       나머지 = 나머지 x 10 + 내려온 숫자
 *       배수표에서 "나머지 이하인 가장 큰 배수 D x k" 를 찾는다 (compare_abs 재사용)
 *       나머지 -= D x k   (bn_sub 재사용, 자리마다 딱 1번)
 *       k = 이번 자리의 몫
 */
BigNum *bn_div(BigNum *a, BigNum *b)
{
    BigNum *N, *D, *Q, *R, *tmp;
    BigNum *table[10];      /* table[k] = D x k  (k = 1 ~ 9) */
    Node *p;
    int i, k;

    if (is_zero(b)) return NULL;

    N = new_num();
    for (p = a->head; p != NULL; p = p->next) push_back(N, p->digit);
    for (i = 0; i < b->frac + DIV_PRECISION; i++) push_back(N, 0);

    D = new_num();
    for (p = b->head; p != NULL; p = p->next) push_back(D, p->digit);
    for (i = 0; i < a->frac; i++) push_back(D, 0);
    normalize(D);   /* 0.03 -> 003 -> 3 */

    /* 배수표 : table[1] = D,  table[k] = table[k-1] + D */
    table[1] = new_num();
    for (p = D->head; p != NULL; p = p->next) push_back(table[1], p->digit);
    for (k = 2; k <= 9; k++) table[k] = bn_add(table[k - 1], D);   /* 덧셈 재사용 */

    Q = new_num();          /* 몫 */
    R = new_num();          /* 나머지 */
    push_back(R, 0);

    for (p = N->head; p != NULL; p = p->next) {
        push_back(R, p->digit);      /* 나머지 x 10 + 내려온 숫자 */
        normalize(R);

        /* 나머지 이하인 가장 큰 배수 찾기 : k 는 0 ~ 9 */
        k = 0;
        while (k < 9 && compare_abs(table[k + 1], R) <= 0) k++;

        if (k > 0) {                 /* 나머지 -= D x k  (뺄셈은 1번) */
            tmp = bn_sub(R, table[k]);
            free_num(R);
            R = tmp;
        }
        push_back(Q, k);             /* k 가 이번 자리의 몫 */
    }

    Q->frac = DIV_PRECISION;
    Q->sign = a->sign * b->sign;
    normalize(Q);

    for (k = 1; k <= 9; k++) free_num(table[k]);   /* 배수표 해제 */
    free_num(N);
    free_num(D);
    free_num(R);
    return Q;
}

/* ================================================================
 * [PART 5] 토큰, 큐, 스택
 *
 * 토큰 하나 = 연결 리스트 노드 하나.
 * 같은 노드를 큐에 넣었다가, 스택에 넣었다가 옮겨 다니므로 복사가 필요 없다.
 * ================================================================ */
typedef enum { T_NUM, T_OP, T_LPAREN, T_RPAREN, T_START } TokenType;

typedef struct Token {
    TokenType type;
    char op;              /* '+', '-', '*', '/' */
    char *text;           /* 숫자 문자열 (T_NUM 일 때만) */
    struct Token *next;
} Token;

Token *new_token(TokenType type, char op, char *text)
{
    Token *t = (Token *)xmalloc(sizeof(Token));
    t->type = type;
    t->op = op;
    t->text = text;
    t->next = NULL;
    return t;
}

void free_token(Token *t)
{
    if (t == NULL) return;
    free(t->text);
    free(t);
}

/* ----- 큐 (FIFO) : rear 로 넣고 front 에서 꺼낸다 ----- */
typedef struct {
    Token *front;
    Token *rear;
} Queue;

void enqueue(Queue *q, Token *t)
{
    t->next = NULL;
    if (q->rear == NULL) q->front = t;
    else q->rear->next = t;
    q->rear = t;
}

Token *dequeue(Queue *q)
{
    Token *t = q->front;
    if (t == NULL) return NULL;
    q->front = t->next;
    if (q->front == NULL) q->rear = NULL;
    t->next = NULL;
    return t;
}

void clear_queue(Queue *q)
{
    Token *t;
    while ((t = dequeue(q)) != NULL) free_token(t);
}

/* ----- 연산자 스택 (LIFO) : top 에서만 넣고 뺀다 ----- */
void push(Token **top, Token *t)
{
    t->next = *top;
    *top = t;
}

Token *pop(Token **top)
{
    Token *t = *top;
    if (t == NULL) return NULL;
    *top = t->next;
    t->next = NULL;
    return t;
}

/* ----- 숫자 스택 (LIFO) : 계산할 때 BigNum* 을 쌓는다 ----- */
typedef struct NumNode {
    BigNum *num;
    struct NumNode *next;
} NumNode;

void num_push(NumNode **top, BigNum *n)
{
    NumNode *p = (NumNode *)xmalloc(sizeof(NumNode));
    p->num = n;
    p->next = *top;
    *top = p;
}

BigNum *num_pop(NumNode **top)
{
    NumNode *p = *top;
    BigNum *n;
    if (p == NULL) return NULL;
    n = p->num;
    *top = p->next;
    free(p);
    return n;
}

/* ================================================================
 * [PART 6] 토큰화 -> 후위 변환 -> 계산
 * ================================================================ */

const char *error_msg = NULL;   /* 오류가 나면 여기에 메시지를 적는다 */

static int fail(const char *msg)
{
    error_msg = msg;
    return 0;
}

/*
 * (1) 토큰화 : 문자열을 토큰으로 잘라 큐에 넣으면서 문법도 검사한다.
 *     prev = 바로 앞 토큰의 종류.  "앞에 무엇이 왔는가" 만 보면 오류를 다 잡을 수 있다.
 *
 *     현재 \ 앞(prev)  | 시작 | 숫자      | 연산자 | (    | )
 *     -----------------+------+-----------+--------+------+----------
 *     숫자             | OK   | 오류      | OK     | OK   | * 삽입
 *     (                | OK   | * 삽입    | OK     | OK   | * 삽입
 *     )                | 오류 | OK        | 오류   | 오류 | OK
 *     + * /            | 오류 | OK        | 오류   | 오류 | OK
 *     -                | 0 삽입 | OK      | 오류   | 0 삽입 | OK
 *
 *     맨 앞이나 '(' 바로 뒤의 '-' 는 음수 : 앞에 0 을 넣어 "-3" -> "0-3" 으로 처리
 */
int tokenize(const char *s, Queue *q)
{
    int i = 0, depth = 0, start, dots, digits;
    TokenType prev = T_START;
    char c, *text;

    while (s[i] != '\0') {
        c = s[i];

        if (isspace((unsigned char)c)) { i++; continue; }

        if (isdigit((unsigned char)c) || c == '.') {
            if (prev == T_NUM) return fail("missing operator between numbers");
            if (prev == T_RPAREN) enqueue(q, new_token(T_OP, '*', NULL));

            start = i;
            dots = 0;
            digits = 0;
            while (isdigit((unsigned char)s[i]) || s[i] == '.') {
                if (s[i] == '.') dots++;
                else digits++;
                i++;
            }
            if (dots > 1 || digits == 0) return fail("invalid number format");

            text = (char *)xmalloc(i - start + 1);
            memcpy(text, s + start, i - start);
            text[i - start] = '\0';
            enqueue(q, new_token(T_NUM, 0, text));
            prev = T_NUM;
            continue;
        }

        if (c == '(') {
            if (prev == T_NUM || prev == T_RPAREN)
                enqueue(q, new_token(T_OP, '*', NULL));   /* 2(3+2) -> 2*(3+2) */
            enqueue(q, new_token(T_LPAREN, 0, NULL));
            depth++;
            prev = T_LPAREN;
        } else if (c == ')') {
            if (depth == 0) return fail("mismatched parentheses");
            if (prev != T_NUM && prev != T_RPAREN) return fail("empty parentheses or missing operand");
            enqueue(q, new_token(T_RPAREN, 0, NULL));
            depth--;
            prev = T_RPAREN;
        } else if (c == '+' || c == '-' || c == '*' || c == '/') {
            if (prev == T_NUM || prev == T_RPAREN) {
                enqueue(q, new_token(T_OP, c, NULL));
            } else if (c == '-' && (prev == T_START || prev == T_LPAREN)) {
                char *zero = (char *)xmalloc(2);
                strcpy(zero, "0");
                enqueue(q, new_token(T_NUM, 0, zero));   /* -3 -> 0-3 */
                enqueue(q, new_token(T_OP, '-', NULL));
            } else {
                return fail("invalid operator position");
            }
            prev = T_OP;
        } else {
            return fail("invalid character");
        }
        i++;
    }

    if (prev == T_START) return fail("empty expression");
    if (depth != 0) return fail("mismatched parentheses");
    if (prev == T_OP) return fail("expression ends with an operator");
    return 1;
}

/* 연산자 우선순위 */
int priority(char op)
{
    if (op == '*' || op == '/') return 2;
    return 1;   /* + - */
}

/*
 * (2) 중위 -> 후위 변환 (연산자 스택 사용)
 *   숫자   : 바로 출력
 *   (      : 스택에 push
 *   )      : ( 가 나올 때까지 pop 해서 출력, ( 는 버림
 *   연산자 : 스택 top 의 우선순위가 나보다 크거나 같으면 pop 해서 출력, 그 다음 push
 *   끝     : 스택에 남은 것 전부 pop 해서 출력
 */
void infix_to_postfix(Queue *in, Queue *out)
{
    Token *ops = NULL;   /* 연산자 스택의 top */
    Token *t;

    while ((t = dequeue(in)) != NULL) {
        if (t->type == T_NUM) {
            enqueue(out, t);
        } else if (t->type == T_LPAREN) {
            push(&ops, t);
        } else if (t->type == T_RPAREN) {
            while (ops->type != T_LPAREN) enqueue(out, pop(&ops));
            free_token(pop(&ops));   /* ( 버림 */
            free_token(t);           /* ) 버림 */
        } else {
            while (ops != NULL && ops->type == T_OP && priority(ops->op) >= priority(t->op))
                enqueue(out, pop(&ops));
            push(&ops, t);
        }
    }
    while (ops != NULL) enqueue(out, pop(&ops));
}

/*
 * (3) 후위식 계산 (숫자 스택 사용)
 *   숫자   : BigNum 으로 만들어 push
 *   연산자 : b = pop, a = pop, a (op) b 를 계산해서 push
 *   끝     : 스택에 남은 하나가 정답
 */
int evaluate(Queue *postfix, BigNum **result)
{
    NumNode *stack = NULL;
    Token *t;
    BigNum *a, *b, *r = NULL;

    while ((t = dequeue(postfix)) != NULL) {
        if (t->type == T_NUM) {
            num_push(&stack, num_from_string(t->text));
        } else {
            b = num_pop(&stack);   /* 나중에 들어간 것이 오른쪽 피연산자 */
            a = num_pop(&stack);
            switch (t->op) {
            case '+': r = bn_add(a, b); break;
            case '-': r = bn_sub(a, b); break;
            case '*': r = bn_mul(a, b); break;
            case '/': r = bn_div(a, b); break;
            }
            free_num(a);
            free_num(b);
            if (r == NULL) {                         /* 0 으로 나눔 */
                free_token(t);
                while (stack != NULL) free_num(num_pop(&stack));
                return fail("division by zero");
            }
            num_push(&stack, r);
        }
        free_token(t);
    }
    *result = num_pop(&stack);
    return 1;
}

/* ================================================================
 * [PART 7] main
 * ================================================================ */

/* 입력 전체를 길이 제한 없이 읽는다 : 버퍼가 차면 2배로 늘린다 */
char *read_all(FILE *fp)
{
    int size = 64, len = 0, c;
    char *buf = (char *)xmalloc(size);

    while ((c = fgetc(fp)) != EOF) {
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        if (len + 1 >= size) {
            char *bigger;
            size *= 2;
            bigger = (char *)realloc(buf, size);
            if (bigger == NULL) { free(buf); printf("Error : out of memory\n"); exit(1); }
            buf = bigger;
        }
        buf[len++] = (char)c;
    }
    while (len > 0 && buf[len - 1] == ' ') len--;   /* 끝 공백 제거 */
    buf[len] = '\0';
    return buf;
}

int main(int argc, char *argv[])
{
    FILE *fp = stdin;
    Queue infix = { NULL, NULL };
    Queue postfix = { NULL, NULL };
    BigNum *result = NULL;
    char *expr;
    int ok;

    if (argc > 1) {                     /* ./a.out input 형태도 지원 */
        fp = fopen(argv[1], "r");
        if (fp == NULL) { printf("Error : cannot open %s\n", argv[1]); return 1; }
    }

    printf("======== Welcome to infinite calculator! ========\n");
    printf("Enter the expression in infix notation :\n");

    expr = read_all(fp);
    if (fp != stdin) fclose(fp);
    printf("Input : %s\n", expr);

    ok = tokenize(expr, &infix);                 /* (1) */
    if (ok) {
        infix_to_postfix(&infix, &postfix);      /* (2) */
        ok = evaluate(&postfix, &result);        /* (3) */
    }

    if (ok) {
        printf("Result : ");
        print_num(result);
        printf("\n");
    } else {
        printf("Error : %s\n", error_msg);
    }

    /* 정리 : 오류로 중간에 멈췄어도 남은 것을 모두 해제 */
    clear_queue(&infix);
    clear_queue(&postfix);
    free_num(result);
    free(expr);
    return ok ? 0 : 1;
}
