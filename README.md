# gui-messenger-project
오픈소스 프로젝트 수업의 팀프로젝트 과제.

## 빌드와 실행

Ubuntu에서 C 컴파일러, GNU Make, GTK4 개발 패키지를 사용합니다.

```sh
sudo apt install build-essential pkg-config libgtk-4-dev libcrypt-dev
make
./messenger_server            # 기본 포트 9100, 데이터는 data/
./messenger_client            # 다른 PC에서는 ./messenger_client 서버IP 9100
```

기본 포트는 9100입니다. 서버는 접속마다 쓰레드 하나를 만들어 줄 단위 명령을 처리합니다.
사용자는 `data/users.txt`에 비밀번호 해시로 저장됩니다.
올린 파일은 `data/files/`에 저장되고 같은 방 사용자만 받을 수 있습니다.
로그인하면 `lobby` 방에 들어가며 방을 만들거나 다른 방으로 이동할 수 있습니다.

클라이언트는 GTK4로 만들었고, 읽기와 쓰기 쓰레드가 소켓을 맡고 화면 갱신은
`g_idle_add()`로 메인 쓰레드에서 처리합니다.
채팅방 목록을 눌러 방을 옮기고, `파일 보내기…`와 `받기` 버튼으로 파일을 주고받습니다.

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
