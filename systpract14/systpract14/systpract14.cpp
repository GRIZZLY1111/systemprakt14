// systpract14.cpp : Этот файл содержит функцию "main". Здесь начинается и заканчивается выполнение программы.
//

#define MAX_CLIENTS 20
#define CLUB_CAPACITY 4

#include <iostream>
#include <Windows.h>
#include <conio.h>

/**
* Структура записи о посетителе
*/
struct ClientRecord {
    DWORD threadId; // Идентификатор потока
    DWORD arriveTick; // Время прихода посетителя
    DWORD startTick; // Время начала обслуживания
    DWORD endTick; // Время завершения обслуживания
    BOOL served; // Был ли обслужен
    BOOL timeout; // Ушел ли по таймауту
};
/**
* Состояние компьютерного клуба
*/
struct ClubState {
    ClientRecord clients[MAX_CLIENTS]; // Информация о посетителях
    LONG currentVisitors; // Текущее число занятых мест
    LONG maxVisitors; // Максимум одновременно занятых мест
    LONG servedCount; // Количество обслуженных посетителей
    LONG timeoutCount; // Количество ушедших по таймауту
};

ClubState g_state = { 0 };
HANDLE g_hSemaphore = NULL;
CRITICAL_SECTION g_cs;
BOOL g_finishObserver = FALSE;
HANDLE g_hThreads[MAX_CLIENTS + 1];
BOOL g_useSemaphore = TRUE; // Режим работы

// Поток посетителя
DWORD WINAPI ClientThread(LPVOID lpParam) {
    int index = (int)lpParam;
    Sleep(10);
    EnterCriticalSection(&g_cs);
    srand(GetTickCount64()+index);
    LeaveCriticalSection(&g_cs);

    EnterCriticalSection(&g_cs);
    g_state.clients[index].threadId = GetCurrentThreadId();
    g_state.clients[index].arriveTick = GetTickCount64();
    LeaveCriticalSection(&g_cs);

    bool accessGranted = FALSE;

    if (g_useSemaphore) {
        DWORD waitResult = WaitForSingleObject(g_hSemaphore, 3000);
        if (waitResult == WAIT_OBJECT_0) 
            accessGranted = TRUE;
        else {
            EnterCriticalSection(&g_cs);
            g_state.clients[index].timeout = TRUE;
            g_state.timeoutCount++;
            LeaveCriticalSection(&g_cs);
        }
    }
    else {
        accessGranted = TRUE;
    }

    if (accessGranted) {
        EnterCriticalSection(&g_cs);
        g_state.clients[index].served = TRUE;
        g_state.clients[index].startTick = GetTickCount64();
        g_state.currentVisitors++;
        if (g_state.currentVisitors > g_state.maxVisitors) {
            g_state.maxVisitors = g_state.currentVisitors;
        }
        LeaveCriticalSection(&g_cs);

        srand(GetTickCount64() + index);
        int trash = (2000 + (rand() % 3001));
        int sleep = (2000 + (rand() % 3001));
        trash = (2000 + (rand() % 3001));

        Sleep(sleep);

        EnterCriticalSection(&g_cs);
        g_state.clients[index].endTick = GetTickCount64();
        g_state.currentVisitors--;
        g_state.servedCount++;
        LeaveCriticalSection(&g_cs);

        if (g_useSemaphore) {
            ReleaseSemaphore(g_hSemaphore, 1, NULL);
        }
    }
    return 0;
}

// Поток наблюдателя
DWORD WINAPI ObserverThread(LPVOID lpParam) {
    while (!g_finishObserver) {
        Sleep(500);

        EnterCriticalSection(&g_cs);
        std::cout << "\r[Наблюдатель] Занято: " << g_state.currentVisitors
            << " | Обслужено: " << g_state.servedCount
            << " | Таймауты: " << g_state.timeoutCount << "   " << std::flush;
        LeaveCriticalSection(&g_cs);
    }
    return 0;
}

int main() {
    setlocale(0, "rus");

    std::cout << "Компьютерный клуб: "<< std::endl;
    std::cout << "1. Работа с семафором" << std::endl;
    std::cout << "2. Работа без семафора" << std::endl;
    std::cout << "Выберите вариант: ";

    int choice;
    std::cin >> choice;
    std::cout << std::endl;
    if (choice == 2) {
        g_useSemaphore = FALSE;
    }


    InitializeCriticalSection(&g_cs);
    if (g_useSemaphore) {
        g_hSemaphore = CreateSemaphore(NULL, CLUB_CAPACITY, CLUB_CAPACITY, NULL);
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        g_hThreads[i] = CreateThread(NULL, 0, ClientThread, (LPVOID)i, 0, NULL);
        int priority = THREAD_PRIORITY_NORMAL;
        if (i >= 8 && i < 16) {
            priority = THREAD_PRIORITY_BELOW_NORMAL;
        }
        if (i >= 16) {
            priority = THREAD_PRIORITY_HIGHEST;
        }
        SetThreadPriority(g_hThreads[i], priority);
    }

    g_hThreads[MAX_CLIENTS] = CreateThread(NULL, 0, ObserverThread, NULL, 0, NULL);

    SetThreadPriority(g_hThreads[MAX_CLIENTS+1], THREAD_PRIORITY_LOWEST);

    WaitForMultipleObjects(MAX_CLIENTS, g_hThreads, TRUE, INFINITE);

    g_finishObserver = TRUE;

    WaitForSingleObject(g_hThreads[MAX_CLIENTS], INFINITE);

    std::cout << "\n\tИТОГ:" << std::endl;
    std::cout << "Режим: "; 
    if(g_useSemaphore)
        std::cout << "С семафором" << std::endl;
    else
        std::cout << "Без семафора" << std::endl;
    std::cout << "Максимум одновременно занятых мест: " << g_state.maxVisitors << std::endl;
    std::cout << "Всего обслужено: " << g_state.servedCount << std::endl;
    std::cout << "Ушло по таймауту: " << g_state.timeoutCount << std::endl;

    if (g_state.servedCount > 0) {
        DWORD totalServiceTime = 0;
        DWORD totalWaitTime = 0;
        int count = 0;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (g_state.clients[i].served) {
                totalServiceTime += (g_state.clients[i].endTick - g_state.clients[i].startTick);
                totalWaitTime += (g_state.clients[i].startTick - g_state.clients[i].arriveTick);
                count++;
            }
        }
        std::cout << "Среднее время обслуживания: " << (totalServiceTime / count) << " миллисекунды" << std::endl;
        std::cout << "Среднее время ожидания: " << (totalWaitTime / count) << " миллисекунды" << std::endl;
    }

    if (g_state.timeoutCount > 0) {
        std::cout << "\nСписок ушедших по таймауту (ID потока): " << std::endl;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (g_state.clients[i].timeout)
                std::cout << "Клиент " << (i + 1) << " (ThreadID: " << g_state.clients[i].threadId << ")" << std::endl;
        }
    }

    if (g_hSemaphore) {
        CloseHandle(g_hSemaphore);
    }

    DeleteCriticalSection(&g_cs);

    for (int i = 0; i <= MAX_CLIENTS; i++) {
        CloseHandle(g_hThreads[i]);
    }

    std::cout << "\nНажмите любую клавишу...";
    _getch();
    return 0;
}

// Запуск программы: CTRL+F5 или меню "Отладка" > "Запуск без отладки"
// Отладка программы: F5 или меню "Отладка" > "Запустить отладку"

// Советы по началу работы 
//   1. В окне обозревателя решений можно добавлять файлы и управлять ими.
//   2. В окне Team Explorer можно подключиться к системе управления версиями.
//   3. В окне "Выходные данные" можно просматривать выходные данные сборки и другие сообщения.
//   4. В окне "Список ошибок" можно просматривать ошибки.
//   5. Последовательно выберите пункты меню "Проект" > "Добавить новый элемент", чтобы создать файлы кода, или "Проект" > "Добавить существующий элемент", чтобы добавить в проект существующие файлы кода.
//   6. Чтобы снова открыть этот проект позже, выберите пункты меню "Файл" > "Открыть" > "Проект" и выберите SLN-файл.
