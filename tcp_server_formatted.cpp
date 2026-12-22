// TCP-сервер: принимает подключение клиента, отправляет ему вопрос
// и обменивается с ним текстовыми сообщениями.

#include <winsock2.h>   // Функции Windows для работы с сетевыми сокетами.
#include <iostream>     // Ввод и вывод в консоль: cin, cout.
#include <string>       // Тип string для хранения текста.

#pragma comment(lib, "Ws2_32.lib") // Подключаем библиотеку Winsock при сборке.

using namespace std;

#define SRV_PORT 1234   // Порт, на котором сервер ожидает подключения.
#define BUF_SIZE 64     // Размер буфера: до 63 байт текста и завершающий '\0'.

const string QUEST = "Who are you?\n"; // Первое сообщение, которое отправляет сервер.

int main() {
    // Запускаем Winsock версии 2.2.
    WSADATA ws{};
    int err = WSAStartup(0x0202, &ws);

    if (err != 0) {
        cout << "WSAStartup: " << err << endl;
        return 1;
    }

    // Создаём IPv4-сокет с потоковой передачей данных (TCP).
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);

    if (s == INVALID_SOCKET) {
        cout << "socket: " << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }

    // sin — адрес сервера, from_sin — адрес подключившегося клиента.
    sockaddr_in sin{}, from_sin{};

    sin.sin_family = AF_INET;          // Используем IPv4.
    sin.sin_addr.s_addr = 0;           // Принимаем подключения на всех локальных IPv4-адресах.
    sin.sin_port = htons(SRV_PORT);    // Устанавливаем порт сервера в сетевом порядке байтов.

    // Привязываем сокет к выбранному адресу и порту.
    if (bind(s, (sockaddr*)&sin, sizeof(sin)) == SOCKET_ERROR) {
        cout << "bind: " << WSAGetLastError() << endl;
        closesocket(s);
        WSACleanup();
        return 1;
    }

    // msg — сообщение сервера, msg1 — полученное сообщение клиента.
    string msg, msg1;

    // Переводим сокет в режим ожидания подключений.
    // Число 3 задаёт размер очереди ожидающих подключений.
    if (listen(s, 3) == SOCKET_ERROR) {
        cout << "listen: " << WSAGetLastError() << endl;
        closesocket(s);
        WSACleanup();
        return 1;
    }

    cout << "TCP server: port " << SRV_PORT << ". Start the client.\n" << flush;

    bool running = true;

    // Сервер последовательно обслуживает подключающихся клиентов.
    while (running) {
        int from_len = sizeof(from_sin);

        // Принимаем подключение. s_new — отдельный сокет для общения с этим клиентом.
        SOCKET s_new = accept(s, (sockaddr*)&from_sin, &from_len);

        if (s_new == INVALID_SOCKET) {
            cout << "accept: " << WSAGetLastError() << endl;
            err = 1;
            break;
        }

        cout << "new connected client!" << endl;

        char buf[BUF_SIZE]{}; // Буфер для сообщения, полученного от клиента.
        msg = QUEST;           // Начинаем диалог с вопроса.

        // Цикл обмена сообщениями с текущим клиентом.
        while (1) {
            // Размер строки + 1 байт для завершающего нулевого символа.
            int msg_size = (int)msg.size() + 1;
            int sent = 0, n = 0;

            // send() может отправить не все данные за один вызов,
            // поэтому при необходимости отправляем оставшуюся часть.
            while (sent < msg_size) {
                n = send(s_new, msg.c_str() + sent, msg_size - sent, 0);

                if (n <= 0)
                    break;

                sent += n; // Учитываем количество действительно отправленных байтов.
            }

            if (sent != msg_size) {
                cout << "send failed\n";
                break;
            }

            int used = 0; // Количество байтов, уже помещённых в буфер.

            // Получаем сообщение по одному байту, пока не встретим '\0'.
            // TCP передаёт поток байтов и сам по себе не сохраняет границы сообщений.
            do {
                from_len = recv(s_new, buf + used, 1, 0);

                if (from_len <= 0)
                    break;

                ++used;
            } while (buf[used - 1] != '\0' && used < BUF_SIZE);

            if (from_len <= 0) {
                // recv() возвращает 0 при закрытии соединения и SOCKET_ERROR при ошибке.
                cout << "recv: "
                     << (from_len == 0 ? 0 : WSAGetLastError())
                     << " (0 = closed)\n";
                break;
            }

            // Если нулевой символ не поместился в буфер, сообщение слишком длинное.
            if (buf[used - 1] != '\0') {
                cout << "Message too long\n";
                break;
            }

            msg1 = buf; // Преобразуем полученную C-строку в string.
            cout << "C=>S: " << msg1 << endl;

            // Если клиент прислал Bye, завершаем диалог.
            if (msg1 == "Bye")
                break;

            // Вводим следующий ответ сервера вручную.
            do {
                cout << "S=>C: ";

                if (!getline(cin, msg)) {
                    running = false;
                    break;
                }

                if (msg.size() >= BUF_SIZE)
                    cout << "Maximum 63 bytes; try again.\n";

            } while (msg.size() >= BUF_SIZE);

            if (!running)
                break;
        }

        closesocket(s_new); // Закрываем сокет текущего клиента.
        cout << "client is lost" << endl;
    }

    closesocket(s); // Закрываем слушающий сокет сервера.
    WSACleanup();   // Завершаем работу Winsock и освобождаем его ресурсы.

    return err;
}
