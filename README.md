# gui-messenger-project
오픈소스 프로젝트 수업의 팀프로젝트 과제.

## 빌드와 실행

Ubuntu에서 C 컴파일러와 GNU Make를 사용합니다. 비밀번호 해시에 `libcrypt-dev`가 필요합니다.

```sh
make
./messenger_server [포트] [데이터 디렉터리]
```

기본 포트는 9100입니다. 서버는 접속마다 쓰레드 하나를 만들어 줄 단위 명령을 처리합니다.
사용자는 `data/users.txt`에 비밀번호 해시로 저장됩니다.
올린 파일은 `data/files/`에 저장되고 같은 방 사용자만 받을 수 있습니다.
로그인하면 `lobby` 방에 들어가며 방을 만들거나 다른 방으로 이동할 수 있습니다.

## 프로토콜

한 줄에 명령 하나를 보냅니다.

| 클라이언트 → 서버 | 서버 → 클라이언트 |
|---|---|
| `REGISTER 이름 비밀번호` | `OK REGISTER 이름` |
| `LOGIN 이름 비밀번호` | `OK LOGIN 이름`, `JOINED 방` |
| `MSG 내용` | `MSG 방 보낸이 내용` |
| `CREATE 방`, `JOIN 방`, `ROOMS`, `WHO` | `ROOMS 방:인원 …`, `USERS 방 이름 …`, `INFO 방 내용` |
| `SEND 크기 파일명` + 데이터 | `OK SEND 번호`, `FILE 번호 크기 보낸이 파일명` |
| `GET 번호` | `DATA 번호 크기 파일명` + 데이터 |
| `QUIT` | `OK QUIT` |

오류는 `ERR 명령 이유` 형식으로 돌려줍니다.
