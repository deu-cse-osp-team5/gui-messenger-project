# gui-messenger-project
오픈소스 프로젝트 수업의 팀프로젝트 과제.

## 빌드와 실행

Ubuntu에서 C 컴파일러와 GNU Make를 사용합니다.

```sh
make
./messenger_server [포트]
```

기본 포트는 9100입니다. 서버는 접속마다 쓰레드 하나를 만들어 줄 단위 명령을 처리합니다.
로그인한 사용자는 모두 `lobby` 방에서 대화합니다.

## 프로토콜

한 줄에 명령 하나를 보냅니다.

| 클라이언트 → 서버 | 서버 → 클라이언트 |
|---|---|
| `LOGIN 이름` | `OK LOGIN 이름`, `JOINED 방` |
| `MSG 내용` | `MSG 방 보낸이 내용` |
| `WHO` | `USERS 방 이름 …`, `INFO 방 내용` |
| `QUIT` | `OK QUIT` |

오류는 `ERR 명령 이유` 형식으로 돌려줍니다.
