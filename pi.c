/*
 * pi.c - 우리 무한 소수 계산기의 함수(bn_add, bn_sub, bn_mul, bn_div)만으로 원주율 구하기
 *
 * 빌드 : gcc -std=c99 -DDIV_PRECISION=1010 pi.c -o pi
 * 실행 : ./pi 1000        (소수점 아래 1000자리)
 *
 * 공식 (마친 공식, 1706)
 *   π = 16 × arctan(1/5) − 4 × arctan(1/239)
 *
 * arctan 의 테일러 급수
 *   arctan(1/x) = 1/x − 1/(3x³) + 1/(5x⁵) − 1/(7x⁷) + ...
 *
 * 나눗셈 정밀도(DIV_PRECISION)는 구하려는 자릿수보다 10자리쯤 크게 잡는다.
 * (항마다 버림 오차가 조금씩 쌓이기 때문에 여유 자릿수가 필요)
 */
#define main calc_main
#include "calc.c"
#undef main
#include <time.h>

static BigNum *num_from_int(long v)
{
    char buf[32];
    sprintf(buf, "%ld", v);
    return num_from_string(buf);
}

/* arctan(1/x) 를 테일러 급수로 : 항이 0 (정밀도 밖) 이 될 때까지 더한다 */
static BigNum *arctan_inv(long x, int *terms)
{
    BigNum *sum = num_from_int(0);
    BigNum *one = num_from_int(1);
    BigNum *power = num_from_int(x);        /* x^(2k+1) */
    BigNum *x2 = num_from_int(x * x);
    BigNum *odd, *den, *term, *tmp;
    long k;

    for (k = 0;; k++) {
        odd = num_from_int(2 * k + 1);
        den = bn_mul(power, odd);           /* (2k+1) × x^(2k+1) */
        term = bn_div(one, den);            /* 1 / ((2k+1) x^(2k+1)) */
        free_num(odd);
        free_num(den);

        if (is_zero(term)) { free_num(term); break; }

        if (k % 2 == 0) tmp = bn_add(sum, term);   /* + − + − ... */
        else            tmp = bn_sub(sum, term);
        free_num(sum);
        free_num(term);
        sum = tmp;

        tmp = bn_mul(power, x2);            /* 다음 항을 위해 x² 를 곱함 */
        free_num(power);
        power = tmp;
    }
    *terms = (int)k;
    free_num(one);
    free_num(power);
    free_num(x2);
    return sum;
}

int main(int argc, char *argv[])
{
    int digits = (argc > 1) ? atoi(argv[1]) : 100;
    int t5, t239;
    BigNum *a, *b, *c16, *c4, *p, *q, *pi;
    clock_t start = clock();

    if (digits + 5 > DIV_PRECISION) {
        printf("DIV_PRECISION(%d) 을 %d 보다 크게 잡아 다시 컴파일하세요.\n",
               DIV_PRECISION, digits + 5);
        return 1;
    }

    a = arctan_inv(5, &t5);
    b = arctan_inv(239, &t239);
    c16 = num_from_int(16);
    c4 = num_from_int(4);
    p = bn_mul(c16, a);
    q = bn_mul(c4, b);
    pi = bn_sub(p, q);                      /* π = 16·arctan(1/5) − 4·arctan(1/239) */

    while (pi->frac > digits) { pop_back(pi); pi->frac--; }   /* 원하는 자릿수까지 */

    printf("pi (소수점 아래 %d자리) =\n", digits);
    print_num(pi);
    printf("\n\narctan(1/5) %d항, arctan(1/239) %d항, %.2f초\n",
           t5, t239, (double)(clock() - start) / CLOCKS_PER_SEC);

    free_num(a); free_num(b); free_num(c16); free_num(c4);
    free_num(p); free_num(q); free_num(pi);
    return 0;
}
