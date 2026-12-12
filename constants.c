/*
 * constants.c - 우리 계산기의 사칙연산 함수만으로 여러 무한 소수 계산하기
 *
 * 빌드 : gcc -std=c99 -DDIV_PRECISION=110 constants.c -o constants
 * 실행 : ./constants 100      (소수점 아래 100자리)
 *
 *   e   = 1 + 1/1! + 1/2! + 1/3! + ...        (테일러 급수)
 *   √2  : x ← (x + 2/x) / 2 반복              (뉴턴 방법)
 *   φ   = (1 + √5) / 2                         (황금비, √5 도 뉴턴 방법)
 *
 * 정밀도(DIV_PRECISION)는 구하려는 자릿수보다 10자리쯤 크게 잡는다.
 */
#define main calc_main
#include "calc.c"
#undef main

static BigNum *num_from_int(long v)
{
    char buf[32];
    sprintf(buf, "%ld", v);
    return num_from_string(buf);
}

/* e = Σ 1/k!   : term(k) = term(k-1) / k  (나눗셈만 반복) */
static BigNum *calc_e(int *terms)
{
    BigNum *sum = num_from_int(1);
    BigNum *term = num_from_int(1);
    BigNum *kk, *tmp;
    long k;

    for (k = 1;; k++) {
        kk = num_from_int(k);
        tmp = bn_div(term, kk);            /* 1/k! = (1/(k-1)!) / k */
        free_num(kk);
        free_num(term);
        term = tmp;
        if (is_zero(term)) break;          /* 정밀도 밖으로 작아지면 끝 */

        tmp = bn_add(sum, term);
        free_num(sum);
        sum = tmp;
    }
    free_num(term);
    *terms = (int)k;
    return sum;
}

/* √n : 뉴턴 방법  x ← (x + n/x) / 2,  값이 더 이상 안 바뀌면 끝 */
static BigNum *calc_sqrt(long n, int *iters)
{
    BigNum *N = num_from_int(n);
    BigNum *two = num_from_int(2);
    BigNum *x = num_from_int(n);          /* 시작값 x = n */
    BigNum *q, *s, *nx;
    int it = 0;

    for (;;) {
        q = bn_div(N, x);                  /* n / x */
        s = bn_add(x, q);                  /* x + n/x */
        nx = bn_div(s, two);               /* (x + n/x) / 2 */
        free_num(q);
        free_num(s);
        it++;
        if (compare_abs(nx, x) == 0 || it > 1000) { free_num(nx); break; }
        free_num(x);
        x = nx;
    }
    *iters = it;
    free_num(N);
    free_num(two);
    return x;
}

static void print_cut(const char *name, BigNum *v, int digits)
{
    while (v->frac > digits) { pop_back(v); v->frac--; }
    printf("%s = ", name);
    print_num(v);
    printf("\n");
}

int main(int argc, char *argv[])
{
    int digits = (argc > 1) ? atoi(argv[1]) : 100;
    int n_e, n_s2, n_s5;
    BigNum *e, *r2, *r5, *one, *two, *t, *phi;

    if (digits + 5 > DIV_PRECISION) {
        printf("DIV_PRECISION(%d) 을 %d 보다 크게 잡아 다시 컴파일하세요.\n",
               DIV_PRECISION, digits + 5);
        return 1;
    }

    e = calc_e(&n_e);
    r2 = calc_sqrt(2, &n_s2);
    r5 = calc_sqrt(5, &n_s5);
    one = num_from_int(1);
    two = num_from_int(2);
    t = bn_add(one, r5);
    phi = bn_div(t, two);                  /* φ = (1 + √5) / 2 */

    print_cut("e  ", e, digits);
    print_cut("√2 ", r2, digits);
    print_cut("φ  ", phi, digits);
    printf("\ne: %d항,  √2: 뉴턴 %d회,  √5: 뉴턴 %d회\n", n_e, n_s2, n_s5);

    free_num(e); free_num(r2); free_num(r5);
    free_num(one); free_num(two); free_num(t); free_num(phi);
    return 0;
}
