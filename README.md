# 무한 소수 계산기 (Infinite Calculator)

## 폴더 구성

| 위치 | 파일 | 내용 |
|---|---|---|
| 코드 | `calc.c` | 계산기 본체 (이중 연결 리스트 + 큐 + 스택, 사칙연산) |
| 코드 | `input` | 과제 예제 수식 |
| 코드 | `pi.c` | 원주율 계산 데모 (calc.c 함수 사용) |
| 코드 | `constants.c` | e, √2, 황금비 계산 데모 (calc.c 함수 사용) |
| 코드 | `verify_bc.sh` | 리눅스 bc와 결과 비교 스크립트 |
| 사칙연산_방식정리 | `사칙연산_방식선택_최종정리.md` | 연산별 선택 이유, 시간 차이, 검증 결과 (먼저 읽기) |
| 사칙연산_방식정리 | `사칙연산_구현방식_비교.md` | 방식별 원리·예시·장단점·실측 (자세한 버전) |

## 실행 방법 (리눅스, `코드` 폴더에서)

```bash
gcc -Wall -Wextra -std=c99 calc.c      # a.out 생성
./a.out < input                         # 과제 예제 실행
bash verify_bc.sh                       # bc와 결과 비교

gcc -std=c99 -DDIV_PRECISION=110 pi.c -o pi
./pi 100                                # 원주율 100자리

gcc -std=c99 -DDIV_PRECISION=110 constants.c -o constants
./constants 100                         # e, √2, 황금비 100자리
```

## 현재 상태
- 과제 예제 결과: `2575416323526.365365714352`
- 테스트 591개 통과, bc 비교 12개 일치, π·e·√2·φ 1000자리 bc와 일치, valgrind 누수 0바이트
- 나눗셈은 배수표 방식 (반복 뺄셈보다 약 4~5배 빠름)
