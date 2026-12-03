////////////////////////////////////////////////////////////////////////////////
//
//  WindowsProjectKadai1.cpp
//
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
//
//  ヘッダファイル
//
#include <Windows.h>
#include <WinSock.h>
#include <stdio.h>

#include <fstream>
#include <string>
#include <vector>
#include <random>

////////////////////////////////////////////////////////////////////////////////
//
// 使用ライブラリ
//
#pragma comment(lib,"wsock32.lib")
#pragma comment(lib,"msimg32.lib")     // TransparentBlt(白を透明にして重ねる関数)用

////////////////////////////////////////////////////////////////////////////////
//
//  定数定義
//
#define WM_SOCKET       (WM_USER+1)     // ソケット用メッセージ
#define PORT            20000           // 通信ポート番号

#define IDB_CONNECT     1000            // [接続]ボタン
#define IDB_ACCEPT      1001            // [接続待ち]ボタン
#define IDB_REJECT      1002            // [切断]ボタン
#define IDB_SEND        1003            // ★追加：[送信]ボタン
#define IDB_UNDO        1004            // ★追加：[巻き戻し]ボタン
#define IDB_PEN0        1010            // ★追加：ペン選択ボタン(1010〜1015 = 1010 + ペンの番号)

#define IDF_HOSTNAME    2000            // ホスト名入力エディットボックス
#define IDF_ANSWER      2001            // ★追加：解答入力エディットボックス

#define IDE_RECVMSG     3000            // メッセージ受信イベント

#define WINDOW_W        800         // ウィンドウの幅
#define WINDOW_H        600         // ウィンドウの高さ

#define MAX_MESSAGE     128         // メッセージの最大要素数
#define MAX_ARRAY       10000       // 配列の最大要素数

// タイマー用定数
//
#define TIME_LIMIT_MS   60000           // 制限時間（60秒 = 60000ミリ秒）
#define IDT_LIMIT_TIMER 1               // 定期時間チェック用タイマーID

// ★追加
#define PEN_WIDTH       3               // ペンの太さ
#define NUM_COLORS      6               // ペンの種類(0:黒 1:赤 2:青 3:緑 4:黄 5:消しゴム(白))
#define MSG_FXY_LEN     8               // マウス移動通知コマンドの長さ(フラグ1+色1+X3+Y3)
#define MSG_UNDO_LEN    4               // 巻き戻しコマンドの長さ("UNDO")
#define RECV_BUF_SIZE   512             // 受信バッファの大きさ


#define MAX_ODAI        100         // お題の最大個数

// ★追加 接続状態
#define STATE_IDLE         0               // 未接続
#define STATE_WAITING      1               // 接続待ち中・接続処理中
#define STATE_CONNECTED    2               // 接続中(キャンバス有効)

////////////////////////////////////////////////////////////////////////////////
//
//  構造体定義
//
// 座標格納テーブル
typedef struct {
    int   n;                            // 格納している点の数
    int   flag[MAX_ARRAY];              // ペンダウンフラグ(0:線の始点, 1:直前の点と線で結ぶ)
    int   color[MAX_ARRAY];             // ペンの番号(0:黒 1:赤 2:青 3:緑 4:黄 5:消しゴム)
    POINT pos[MAX_ARRAY];               // キャンバス内の座標(キャンバス左上が(0,0))
} POINT_TABLE;

////////////////////////////////////////////////////////////////////////////////
//
//  グローバル変数
//
LPCTSTR lpClassName = "TegakiChatProgram";        // ウィンドウクラス名
LPCTSTR lpWindowName = "TegakiChatProgram";        // タイトルバーにつく名前

SOCKET sock = INVALID_SOCKET;            // ソケット
SOCKET sv_sock = INVALID_SOCKET;            // サーバ用ソケット
HOSTENT* phe;                       // HOSTENT構造体

// ★追加：他メンバーがターン交代や終了画面でEnableWindow()できるようグローバル化ああああああああああああああああああああああああああ
HWND hWndAnswer;                    // 解答入力用エディットボックス
HWND hWndSend;                      // [送信]ボタン
HWND hWndStatus;                    // 状態表示用の文字列

// ★追加
HWND hWndPen[NUM_COLORS];                       // ペン選択ボタン(黒・赤・青・緑・黄・消しゴム)
HWND hWndUndo;                                  // [巻き戻し]ボタン
HPEN hPen[NUM_COLORS];                          // 各ペン(太さ3)
const COLORREF penColors[NUM_COLORS] = {        // 各ペンの色(最後は消しゴム用の白)
    RGB(0, 0, 0), RGB(255, 0, 0), RGB(0, 0, 255), RGB(0, 170, 0), RGB(255, 215, 0), RGB(255, 255, 255) };
const char* penNames[NUM_COLORS] = { "黒", "赤", "青", "緑", "黄", "消しゴム" };   // ボタンの文字
int  penColor = 0;                              // いま選んでいるペンの番号(自分用)


HPEN hPenBlack;                     //黒ペン
HPEN hPenBrown;                     //茶ペン(相手用)


// タイマー状態管理用変数
DWORD startTick = 0;                    // タイマー開始時刻（ミリ秒単位のティック値）
BOOL isTimerRunning = FALSE;            // タイマーが稼働中かどうか（TRUE: 稼働中, FALSE: 停止中）

const RECT d = { 10, 100, 750, 550 };  //描画領域(左上隅のx座標, 左上隅のy座標, 右下隅のx座標, 右下隅のy座標)

int n;                  //カウンタ(自分用)
int flag[MAX_ARRAY];    // ペンダウンフラグ(自分用)
POINT pos[MAX_ARRAY];   //座標格納(自分用)

int n2;                  //カウンタ(相手用)
int flag2[MAX_ARRAY];    // ペンダウンフラグ(相手用)
POINT pos2[MAX_ARRAY];   //座標格納(相手用)

POINT_TABLE myTable;                            // 座標格納テーブル(自分用)
POINT_TABLE peerTable;                          // 座標格納テーブル(相手用)


int  state = STATE_IDLE;                           // 現在の接続状態
char recvBuf[RECV_BUF_SIZE];                    // 受信したがまだ処理していない文字列
int  recvLen = 0;                               // recvBufに入っている文字数


struct Odai
{
    std::string thing; //出題されるもの
};
Odai odai[MAX_ODAI];    // 読み込んだお題の配列
int odaiCount = 0;      // 読み込んだお題の個数
int usedOdai[MAX_ODAI]; // 出題済みのお題の配列番号
int usedCount;          // 出題済みのお題の数

int checkAnswerFlag;

////////////////////////////////////////////////////////////////////////////////
//
//  プロトタイプ宣言
//
LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM);   // ウィンドウ関数

BOOL SockInit(HWND hWnd);                               // ソケット初期化
BOOL SockAccept(HWND hWnd);                             // ソケット接続待ち
BOOL SockConnect(HWND hWnd, LPCSTR host);               // ソケット接続
void WindowInit(HWND hWnd);                             // ウィンドウ初期化

LRESULT CALLBACK OnPaint(HWND, UINT, WPARAM, LPARAM);  // 描画関数
void setData(int f, int x, int y);                   // 描画情報を入れる
BOOL checkMousePos(int x, int y);           // マウスの位置がキャンパスの中かどうか判定する

void TimerStart();                      // タイマー開始（開始時刻を記録）
void TimerStop();                       // タイマー停止
DWORD GetElapsedMs();                   // 経過時間（ミリ秒）を計算
DWORD GetRemainingMs();                 // 残り時間（ミリ秒）を計算
BOOL IsTimeUp();                        // 制限時間に達したか判定

int loadQuestion();                        //お題をテキストファイルから読み込む
std::string giveQuestion(int flag);                        //読み込んだ配列から出題する
int checkAnswer(int);                                      //正誤判定

////////////////////////////////////////////////////////////////////////////////
//
//  WinMain関数 (Windowsプログラム起動時に呼ばれる関数)
//
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPTSTR lpCmdLine, int nCmdShow)
{
    HWND hWnd;                                          // ウィンドウハンドル
    MSG  msg;                                           // メッセージ
    WNDCLASSEX wc;                                      // ウィンドウクラス

    //ウィンドウクラス定義
    wc.hInstance = hInstance;                       // インスタンス
    wc.lpszClassName = lpClassName;                     // クラス名
    wc.lpfnWndProc = WindowProc;                      // ウィンドウ関数名
    wc.style = 0;                               // クラススタイル
    wc.cbSize = sizeof(WNDCLASSEX);              // 構造体サイズ
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION); // アイコンハンドル
    wc.hIconSm = LoadIcon(NULL, IDI_WINLOGO);     // スモールアイコン
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);      // マウスポインタ
    wc.lpszMenuName = NULL;                            // メニュー(なし)
    wc.cbClsExtra = 0;                               // クラス拡張情報
    wc.cbWndExtra = 0;                               // ウィンドウ拡張情報
    wc.hbrBackground = (HBRUSH)COLOR_WINDOW;           // ウィンドウの背景色
    if (!RegisterClassEx(&wc)) return 0;                // ウィンドウクラス登録

    // ウィンドウ生成
    hWnd = CreateWindow(
        lpClassName,                                // ウィンドウクラス名
        lpWindowName,                               // ウィンドウ名
        WS_DLGFRAME | WS_VISIBLE | WS_SYSMENU,          // ウィンドウ属性
        CW_USEDEFAULT,                              // ウィンドウ表示位置(X)
        CW_USEDEFAULT,                              // ウィンドウ表示位置(Y)
        WINDOW_W,                                   // ウィンドウサイズ(X)
        WINDOW_H,                                   // ウィンドウサイズ(Y)
        HWND_DESKTOP,                               // 親ウィンドウハンドル
        NULL,
        hInstance,                                  // インスタンスハンドル
        NULL
    );

    // ウィンドウ表示
    ShowWindow(hWnd, nCmdShow);                         // ウィンドウ表示モード
    UpdateWindow(hWnd);                                 // ウインドウ更新

    // メッセージループ
    while (GetMessage(&msg, NULL, 0, 0)) {                // メッセージを取得
        TranslateMessage(&msg);
        DispatchMessage(&msg);                          // メッセージ送る
    }
    return (int)msg.wParam;                             // プログラム終了
}

////////////////////////////////////////////////////////////////////////////////
//
//  ウィンドウ関数(イベント処理を記述)
//
LRESULT CALLBACK WindowProc(HWND hWnd, UINT uMsg, WPARAM wP, LPARAM lP)
{
    static HWND hWndHost;                       // ホスト名入力用エディットボックス
    static HWND hWndConnect, hWndAccept;        // [接続]ボタンと[接続待ち]ボタン
    static HWND hWndReject;                     // [切断]ボタン

    static BOOL mouseFlg = FALSE;       // 前回の状態 TRUE:描画した、FALSE:描画していない

    switch (uMsg) {
    case WM_CREATE:     // ウィンドウが生成された
        // 文字列表示
        CreateWindow("static", "Host Name",
            WS_CHILD | WS_VISIBLE, 10, 10, 100, 18,
            hWnd, NULL, NULL, NULL);
        CreateWindow(TEXT("static"), TEXT("Camvas"), WS_CHILD | WS_VISIBLE,
            10, 80, 200, 18, hWnd, NULL, NULL, NULL);

        // ★追加：解答欄ラベル表示ああああああああああああああああああああああああああああああああああ
        CreateWindow("static", "Answer (ひらがな)",
            WS_CHILD | WS_VISIBLE, 450, 10, 150, 18,
            hWnd, NULL, NULL, NULL);

        // ホスト名入力用エディットボックス
        hWndHost = CreateWindowEx(WS_EX_CLIENTEDGE, "edit", "",
            WS_CHILD | WS_VISIBLE, 10, 30, 200, 25,
            hWnd, (HMENU)IDF_HOSTNAME, NULL, NULL);
        // [接続]ボタン
        hWndConnect = CreateWindow("button", "接続",
            WS_CHILD | WS_VISIBLE, 220, 30, 50, 25,
            hWnd, (HMENU)IDB_CONNECT, NULL, NULL);
        // [接続待ち]ボタン
        hWndAccept = CreateWindow("button", "接続待ち",
            WS_CHILD | WS_VISIBLE, 275, 30, 90, 25,
            hWnd, (HMENU)IDB_ACCEPT, NULL, NULL);
        // [切断]ボタン
        hWndReject = CreateWindow("button", "切断",
            WS_CHILD | WS_VISIBLE | WS_DISABLED, 375, 30, 50, 25,
            hWnd, (HMENU)IDB_REJECT, NULL, NULL);

        // ★追加：解答入力用エディットボックスああああああああああああああああああああああああ
        hWndAnswer = CreateWindowEx(WS_EX_CLIENTEDGE, "edit", "",
            WS_CHILD | WS_VISIBLE, 450, 30, 200, 25,
            hWnd, (HMENU)IDF_ANSWER, NULL, NULL);
        // ★追加：[送信]ボタン
        hWndSend = CreateWindow("button", "送信",
            WS_CHILD | WS_VISIBLE, 660, 30, 60, 25,
            hWnd, (HMENU)IDB_SEND, NULL, NULL);

        SetFocus(hWndHost);     //フォーカス指定
        SockInit(hWnd);         // ソケット初期化

        hPenBlack = (HPEN)CreatePen(PS_SOLID, 3, RGB(0, 0, 0));     //黒ペンの定義
        hPenBrown = (HPEN)CreatePen(PS_SOLID, 3, RGB(150, 75, 0));  //茶ペンの定義

        return 0L;

    case WM_COMMAND:    // ボタンが押された
        switch (LOWORD(wP)) {
        case IDB_ACCEPT:    // [接続待ち]ボタン押下(サーバー)
            if (SockAccept(hWnd)) {  // 接続待ち要求
                return 0L;      // 接続待ち失敗
            }
            EnableWindow(hWndHost, FALSE);    // [HostName]無効
            EnableWindow(hWndConnect, FALSE); // [接続]    無効
            EnableWindow(hWndAccept, FALSE);  // [接続待ち]無効
            EnableWindow(hWndReject, TRUE);   // [切断]    有効
            return 0L;

        case IDB_CONNECT:   // [接続]ボタン押下(クライアント)
            char host[100];
            GetWindowText(hWndHost, host, sizeof(host));

            if (SockConnect(hWnd, host)) {   // 接続要求
                SetFocus(hWndHost);     // 接続失敗
                return 0L;
            }
            EnableWindow(hWndHost, FALSE);    // [HostName]無効
            EnableWindow(hWndConnect, FALSE); // [接続]    無効
            EnableWindow(hWndAccept, FALSE);  // [接続待ち]無効
            EnableWindow(hWndReject, TRUE);   // [切断]    有効

            return 0L;

        case IDB_REJECT:    // [切断]ボタン押下
            if (sock != INVALID_SOCKET) {    // 自分がクライアント側なら
                // ソケットを閉じる
                closesocket(sock);
                sock = INVALID_SOCKET;
            }
            if (sv_sock != INVALID_SOCKET) { // 自分がサーバ側なら
                // サーバ用ソケットを閉じる
                closesocket(sv_sock);
                sv_sock = INVALID_SOCKET;
            }
            phe = NULL;
            TimerStop();
            KillTimer(hWnd, IDT_LIMIT_TIMER);
            EnableWindow(hWndHost, TRUE);       // [HostName]有効
            EnableWindow(hWndConnect, TRUE);    // [接続]    有効
            EnableWindow(hWndAccept, TRUE);     // [接続待ち]有効
            EnableWindow(hWndReject, FALSE);    // [切断]    無効
            SetFocus(hWndHost);         // フォーカス指定
            return 0L;

        case IDB_SEND:      // ★追加：[送信]ボタン押下あああああああああああああああああああああああ
        {
            char ans[MAX_MESSAGE];
            GetWindowText(hWndAnswer, ans, sizeof(ans)); // 解答テキストを取得

            // 空欄の場合は送信しない
            if (strlen(ans) == 0) {
                return 0L;
            }

            // 接続中であれば相手（出題者側の正誤判定）へ送信
            if (sock != INVALID_SOCKET) {
                char sendBuf[MAX_MESSAGE];
                // 描画データ（先頭が'0'や'1'）と区別するため先頭に 'A' を付加
                sprintf_s(sendBuf, sizeof(sendBuf), "A%s", ans);
                send(sock, sendBuf, (int)strlen(sendBuf) + 1, 0);
            }

            // 送信後、入力欄をクリアしてカーソルを戻す
            SetWindowText(hWndAnswer, "");
            SetFocus(hWndAnswer);
            return 0L;
        }

        } /* end of switch (LOWORD(wP)) */
        return 0L;

    case WM_SOCKET:          // 非同期処理メッセージ
        if (WSAGETSELECTERROR(lP) != 0) { return 0L; }

        switch (WSAGETSELECTEVENT(lP)) {
        case FD_ACCEPT:     // 接続待ち完了通知
        {
            SOCKADDR_IN cl_sin;
            int len = sizeof(cl_sin);
            sock = accept(sv_sock, (LPSOCKADDR)&cl_sin, &len);

            if (sock == INVALID_SOCKET) {
                MessageBox(hWnd, "Accepting connection failed",
                    "Error", MB_OK | MB_ICONEXCLAMATION);
                closesocket(sv_sock);
                sv_sock = INVALID_SOCKET;
                EnableWindow(hWndHost, TRUE);       // [HostName]有効
                EnableWindow(hWndConnect, TRUE);    // [接続]    有効
                EnableWindow(hWndAccept, TRUE);     // [接続待ち]有効
                EnableWindow(hWndReject, FALSE);    // [切断]    無効
                SetFocus(hWndHost);         // フォーカス指定
                return 0L;
            }

#ifndef NO_DNS
            // ホスト名取得
            phe = gethostbyaddr((char*)&cl_sin.sin_addr, 4, AF_INET);
            if (phe) { SetWindowText(hWndHost, phe->h_name); }
#endif  NO_DNS

            // 非同期モード (受信＆切断）
            if (WSAAsyncSelect(sock, hWnd, WM_SOCKET, FD_READ | FD_CLOSE)
                == SOCKET_ERROR) {
                // 接続に失敗したら初期状態に戻す
                MessageBox(hWnd, "WSAAsyncSelect() failed",
                    "Error", MB_OK | MB_ICONEXCLAMATION);
                EnableWindow(hWndHost, TRUE);       // [HostName]有効
                EnableWindow(hWndConnect, TRUE);    // [接続]    有効
                EnableWindow(hWndAccept, TRUE);     // [接続待ち]有効
                EnableWindow(hWndReject, FALSE);    // [切断]    無効
                SetFocus(hWndHost);         // フォーカス指定
                return 0L;
            }

            TimerStart();                                   // 制限時間のカウント開始
            SetTimer(hWnd, IDT_LIMIT_TIMER, 200, NULL);     // 200msごとにWM_TIMERを発生させる
            return 0L;
        }/* end of case FD_ACCEPT: */

        case FD_CONNECT:    // 接続完了通知
            // 非同期モード (受信＆切断)
            if (WSAAsyncSelect(sock, hWnd, WM_SOCKET, FD_READ | FD_CLOSE)
                == SOCKET_ERROR) {
                // 接続に失敗したら初期状態に戻す
                MessageBox(hWnd, "WSAAsyncSelect() failed",
                    "Error", MB_OK | MB_ICONEXCLAMATION);
                EnableWindow(hWndHost, TRUE);       // [HostName]有効
                EnableWindow(hWndConnect, TRUE);    // [接続]    有効
                EnableWindow(hWndAccept, TRUE);     // [接続待ち]有効
                EnableWindow(hWndReject, FALSE);    // [切断]    無効
                SetFocus(hWndHost);         // フォーカス指定
                return 0L;
            }

            TimerStart();                                   // 制限時間のカウント開始
            SetTimer(hWnd, IDT_LIMIT_TIMER, 200, NULL);     // 200msごとにWM_TIMERを発生させる
            return 0L;

        case FD_READ:       //メッセージ受信
            char buf[MAX_MESSAGE];                  // 受信内容を一時的に格納するバッファ
            if (recv(sock, buf, sizeof(buf) - 1, 0) != SOCKET_ERROR) { // 受信できたなら
                sscanf_s(buf, "%1d%3d%3d", &flag2[n2], &pos2[n2].x, &pos2[n2].y); //バッファからフラグと座標を格納
                n2++;
                InvalidateRect(hWnd, &d, FALSE); //格納した座標から再描画
            }
            return 0L;

        case FD_CLOSE:      // 切断された
            MessageBox(hWnd, "切断されました。",
                "Information", MB_OK | MB_ICONINFORMATION);
            SendMessage(hWnd, WM_COMMAND, IDB_REJECT, 0); // 切断処理発行
            return 0L;
        }/* end of switch (WSAGETSELECTEVENT(lP)) */
        return 0L;

    case WM_LBUTTONDOWN:    // マウス左ボタンが押された
        if (checkMousePos(LOWORD(lP), HIWORD(lP))) {   // 描画領域の中なら
            setData(0, LOWORD(lP), HIWORD(lP));       // 線の始点として座標を記録
            n++;
            InvalidateRect(hWnd, &d, FALSE);
            mouseFlg = TRUE;
        }
        else {
            mouseFlg = FALSE;
        }
        return 0L;

    case WM_MOUSEMOVE:  // マウスポインタが移動した
        if (wP == MK_LBUTTON) {  // 左ボタンが押されている
            if (checkMousePos(LOWORD(lP), HIWORD(lP))) {   // 描画領域の中なら
                if (mouseFlg) {                   // 前回描画しているなら
                    setData(1, LOWORD(lP), HIWORD(lP));       // 線の途中として座標を記録
                }
                else {                     // 前回描画していないなら
                    setData(0, LOWORD(lP), HIWORD(lP));       // 線の始点として座標を記録
                }
                mouseFlg = TRUE;
                n++;
                InvalidateRect(hWnd, &d, FALSE);
            }
            else {                     // 描画領域の外なら
                mouseFlg = FALSE;
            }
        }

        return 0L;

    case WM_TIMER:      // 定期タイマーイベント（時間経過チェックと画面更新）
        if (wP == IDT_LIMIT_TIMER) {
            if (IsTimeUp()) {                   // 制限時間に達したか判定
                TimerStop();                    // タイマーを停止
                KillTimer(hWnd, IDT_LIMIT_TIMER); // Win32タイマーを解除
                InvalidateRect(hWnd, NULL, TRUE); // 画面全体を最新表示に更新

                MessageBox(hWnd, "制限時間になりました！", "Time Up", MB_OK | MB_ICONINFORMATION);
            }
            else {
                RECT timerRect = { 440, 10, 750, 55 };
                InvalidateRect(hWnd, &timerRect, TRUE);
            }
        }
        return 0L;

    case WM_PAINT:      // 再描画
        return OnPaint(hWnd, uMsg, wP, lP);

        return 0L;

    case WM_DESTROY:    // ウィンドウが破棄された
        closesocket(sock);
        DeleteObject(hPenBlack);    // 黒ペン削除
        DeleteObject(hPenBrown);    // 茶ペン削除
        PostQuitMessage(0);
        TimerStop();
        KillTimer(hWnd, IDT_LIMIT_TIMER);
        return 0L;
    default:
        return DefWindowProc(hWnd, uMsg, wP, lP);  // 標準メッセージ処理
    }/* end of switch (uMsg) */
}


////////////////////////////////////////////////////////////////////////////////
//
//  ソケット初期化処理
//
BOOL SockInit(HWND hWnd)
{
    WSADATA wsa;
    int ret;
    char ret_buf[80];

    ret = WSAStartup(MAKEWORD(1, 1), &wsa);

    if (ret != 0) {
        wsprintf(ret_buf, "%d is the err", ret);
        MessageBox(hWnd, ret_buf, "Error", MB_OK | MB_ICONSTOP);
        exit(-1);
    }
    return FALSE;
}

////////////////////////////////////////////////////////////////////////////////
//
//  ソケット接続 (クライアント側)
//
BOOL SockConnect(HWND hWnd, LPCSTR host)
{
    SOCKADDR_IN cl_sin; // SOCKADDR_IN構造体

    // ソケットを開く
    sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (sock == INVALID_SOCKET) {        // ソケット作成失敗
        MessageBox(hWnd, "Socket() failed", "Error", MB_OK | MB_ICONEXCLAMATION);
        return TRUE;
    }

    memset(&cl_sin, 0x00, sizeof(cl_sin)); // 構造体初期化
    cl_sin.sin_family = AF_INET;           // インターネット
    cl_sin.sin_port = htons(PORT);       // ポート番号指定

    phe = gethostbyname(host); // アドレス取得

    if (phe == NULL) {
        MessageBox(hWnd, "gethostbyname() failed.",
            "Error", MB_OK | MB_ICONEXCLAMATION);
        return TRUE;
    }
    memcpy(&cl_sin.sin_addr, phe->h_addr, phe->h_length);

    // 非同期モード (接続)
    if (WSAAsyncSelect(sock, hWnd, WM_SOCKET, FD_CONNECT) == SOCKET_ERROR) {
        closesocket(sock);
        sock = INVALID_SOCKET;
        MessageBox(hWnd, "WSAAsyncSelect() failed",
            "Error", MB_OK | MB_ICONEXCLAMATION);
        return TRUE;
    }

    // 接続処理
    if (connect(sock, (LPSOCKADDR)&cl_sin, sizeof(cl_sin)) == SOCKET_ERROR) {
        if (WSAGetLastError() != WSAEWOULDBLOCK) {
            closesocket(sock);
            sock = INVALID_SOCKET;
            MessageBox(hWnd, "connect() failed", "Error", MB_OK | MB_ICONEXCLAMATION);
            return TRUE;
        }
    }
    return FALSE;
}

////////////////////////////////////////////////////////////////////////////////
//
//  接続待ち (サーバ側)
//
BOOL SockAccept(HWND hWnd)
{
    SOCKADDR_IN sv_sin;         // SOCKADDR_IN構造体

    // サーバ用ソケット
    sv_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sv_sock == INVALID_SOCKET) { // ソケット作成失敗
        MessageBox(hWnd, "Socket() failed", "Error", MB_OK | MB_ICONEXCLAMATION);
        return TRUE;
    }

    memset(&sv_sin, 0x00, sizeof(sv_sin));      // 構造体初期化
    sv_sin.sin_family = AF_INET;           // インターネット
    sv_sin.sin_port = htons(PORT);       // ポート番号指定
    sv_sin.sin_addr.s_addr = htonl(INADDR_ANY); // アドレス指定

    if (bind(sv_sock, (LPSOCKADDR)&sv_sin, sizeof(sv_sin)) == SOCKET_ERROR) {
        closesocket(sv_sock);
        sv_sock = INVALID_SOCKET;
        MessageBox(hWnd, "bind() failed", "Error", MB_OK | MB_ICONEXCLAMATION);
        return TRUE;
    }

    if (listen(sv_sock, 5) == SOCKET_ERROR) {
        // 接続待ち失敗
        closesocket(sv_sock);
        sv_sock = INVALID_SOCKET;
        MessageBox(hWnd, "listen() failed", "Error", MB_OK | MB_ICONEXCLAMATION);
        return TRUE;
    }

    // 非同期処理モード (接続待ち)
    if (WSAAsyncSelect(sv_sock, hWnd, WM_SOCKET, FD_ACCEPT) == SOCKET_ERROR) {
        closesocket(sv_sock);
        sv_sock = INVALID_SOCKET;
        MessageBox(hWnd, "WSAAsyncSelect() failed",
            "Error", MB_OK | MB_ICONEXCLAMATION);
        return TRUE;
    }
    return FALSE;
}

////////////////////////////////////////////////////////////////////////////////
//
//  描画関数
//
LRESULT CALLBACK OnPaint(HWND hWnd, UINT uMsg, WPARAM wP, LPARAM lP)
{
    HDC hdc;
    PAINTSTRUCT ps;

    hdc = BeginPaint(hWnd, &ps);

    // 描画領域の初期化
    MoveToEx(hdc, d.left, d.top, NULL);
    LineTo(hdc, d.right, d.top);    // 上横線
    LineTo(hdc, d.right, d.bottom); // 右縦線
    LineTo(hdc, d.left, d.bottom);  // 下横線
    LineTo(hdc, d.left, d.top); // 左縦線

    SelectObject(hdc, hPenBlack);
    for (int i = 0; i < n; i++) {    // 線を描画
        if (flag[i] == 0) {      // 開始点なら、始点を移動
            MoveToEx(hdc, pos[i].x, pos[i].y, NULL);
        }
        else {             // 途中の点なら線を引く
            LineTo(hdc, pos[i].x, pos[i].y);
        }
    }

    SelectObject(hdc, hPenBrown); // 相手用
    for (int i = 0; i < n2; i++) {    // 線を描画
        if (flag2[i] == 0) {      // 開始点なら、始点を移動
            MoveToEx(hdc, pos2[i].x, pos2[i].y, NULL);
        }
        else {             // 途中の点なら線を引く
            LineTo(hdc, pos2[i].x, pos2[i].y);
        }
    }
    char timeBuf[64];
    DWORD remSec = (GetRemainingMs() + 999) / 1000; // 切り上げで残り秒数を算出
    if (isTimerRunning) {
        sprintf_s(timeBuf, sizeof(timeBuf), "残り時間: %lu 秒", remSec);
    }
    else {
        sprintf_s(timeBuf, sizeof(timeBuf), "タイマー停止中");
    }
    TextOut(hdc, 440, 25, timeBuf, (int)strlen(timeBuf));

    EndPaint(hWnd, &ps);

    return 0L;
}

////////////////////////////////////////////////////////////////////////////////
//
//  描画情報を格納
//
void setData(int f, int x, int y)
{
    char buf[MAX_MESSAGE];  //フラグと座標を格納するバッファ
    sprintf_s(buf, sizeof(buf), "%1d%03d%03d", f, x, y);    //バッファに書き込む
    send(sock, buf, strlen(buf) + 1, 0);    // 送信処理

    flag[n] = f;
    pos[n].x = x;
    pos[n].y = y;
}

////////////////////////////////////////////////////////////////////////////////
//
//  マウスの位置がキャンパスの中かどうか判定する
//
BOOL checkMousePos(int x, int y)
{
    if (x >= d.left && x <= d.right
        && y >= d.top && y <= d.bottom) {
        return TRUE;
    }
    return FALSE;
}

////////////////////////////////////////////////////////////////////////////////
//
//  タイマー関数の本体
//

void TimerStart()
{
    startTick = GetTickCount();         // 「今」の時刻を開始時刻として保存
    isTimerRunning = TRUE;
}

void TimerStop()
{
    isTimerRunning = FALSE;
}

DWORD GetElapsedMs()
{
    if (!isTimerRunning) {
        return 0;
    }

    DWORD nowTick = GetTickCount();     // 「今」の時刻を取得
    if (nowTick >= startTick) {
        return nowTick - startTick;
    }
    else {
        return (0xFFFFFFFF - startTick) + nowTick + 1;
    }
}

DWORD GetRemainingMs()
{
    if (!isTimerRunning) {
        return TIME_LIMIT_MS;
    }

    DWORD elapsed = GetElapsedMs();
    if (elapsed >= TIME_LIMIT_MS) {
        return 0;
    }
    return TIME_LIMIT_MS - elapsed;
}

BOOL IsTimeUp()
{
    if (!isTimerRunning) {
        return FALSE;
    }
    return (GetElapsedMs() >= TIME_LIMIT_MS) ? TRUE : FALSE;
}

////////////////////////////////////////////////////////////////////////////////
//
//  お題をテキストファイルから読み込む
//

int loadQuestion()
{
    std::ifstream inFile("theme.txt");
    if (!inFile) {
        MessageBox(NULL, "テキストファイルの読み込みに失敗しました。", "Error", MB_OK | MB_ICONEXCLAMATION);
        return -1;
    }

    std::string line;
    int i = 0;
    while (std::getline(inFile, line) && i < MAX_ODAI) {    //1行ずつ配列に格納する
        // CRLF改行(\r)が付く場合の対策
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        //空の場合の対策
        if (line.empty()) {
            continue;
        }
        odai[i].thing = line;   //配列に格納
        i++;
    }

    odaiCount = i;      //配列に含まれるお題の総数を記録
    return 0;
}

/////////////////////////////////////////////////////////////////////////////////
//
//  読み込んだ配列から出題する
//

std::string giveQuestion(int flag)   //戻り値：文字列(表示するため) 引数：フラグ(制限時間内(flag==1)かを判定するため)
{
    if (odaiCount <= 0) {   //お題の数が0以下の時は実行しない(お題が少なすぎると通知する。)
        return "";
    }
    if (usedCount >= odaiCount) {   //お題が無くなったことを通知
        return "";
    }

    std::random_device seed_gen;    //非決定的な乱数生成器(シード値用)
    std::mt19937 engine(seed_gen());  //メルセンヌツイスタエンジンをシード値で初期化

    //0からお題の数(odaiCount)までの範囲で乱数を分布
    std::uniform_int_distribution<int> dist(0, odaiCount - 1);

    if (flag == 1) {
        int num;
        bool isUsed;
        do {
            num = dist(engine);                 //numに乱数を代入
            isUsed = false;
            for (int i = 0; i < usedCount; i++) {   //被ったらもう一度
                if (usedOdai[i] == num) {
                    isUsed = true;
                    break;
                }
            }
        } while (isUsed);

        usedOdai[usedCount] = num;      //出題済みに記録
        usedCount++;                    //出題数に記録

        return odai[num].thing;
    }
    else {
        return "";
    }
    //flagが0の時は別で作る終了関数に行くようにする
}

int checkAnswer(int) {
    // 作り方メモ odai[num].thingと解答が一致するかを確かめて、正解の場合は正解メッセージを、不正解の場合はもう一度とメッセージを返す
    //       →numを渡す形式に変えて、別の関数でもお題の構造体にアクセスできるようにする
    //       途中に役割交代 or 回答欄のリセットを組み込む、互い(サーバ側、クライアント側)の得点の表示もする
    //       正誤判定と正解かf正解かの表示が終わったらそれぞれの処理(正解の時は役割交代をしてもう一度出題、不正解の時は回答欄をリセット)
    return 0;
};

class RoleManager {
public:
    enum class Role {
        Drawer,   // 出題者（描く人：ペン有効 / 解答欄無効）
        Answerer  // 回答者（答える人：ペン無効 / 解答欄有効）
    };

    explicit RoleManager(Role initial_role = Role::Drawer)
        : current_role_(initial_role) {
    }

    // 解答欄と解答送信ボタンのウィンドウハンドルの紐付け
    void BindControls(HWND hWndAnswer, HWND hWndSend) {
        hWndAnswerEdit_ = hWndAnswer;
        hWndAnswerBtn_ = hWndSend;
        SyncUIState();
    }

    // 役割を設定して反映
    void SetRole(Role role) {
        current_role_ = role;
        SyncUIState();
    }

    // 正解時に描いた人と回答者を入れ替える
    void SwapRolesOnCorrectAnswer() {
        current_role_ = (current_role_ == Role::Drawer) ? Role::Answerer : Role::Drawer;
        SyncUIState();
    }

    Role GetCurrentRole() const { return current_role_; }
    bool CanDraw() const { return current_role_ == Role::Drawer; }
    bool IsAnswerEnabled() const { return current_role_ == Role::Answerer; }

    // 現在の役割に応じて解答欄・送信ボタンの有効/無効を切り替える
    void SyncUIState() const {
        BOOL enable_answer = IsAnswerEnabled() ? TRUE : FALSE;
        if (hWndAnswerEdit_ && IsWindow(hWndAnswerEdit_)) {
            EnableWindow(hWndAnswerEdit_, enable_answer);
            if (!enable_answer) {
                // 出題者になったら解答欄の文字をクリアする
                SetWindowTextA(hWndAnswerEdit_, "");
            }
        }
        if (hWndAnswerBtn_ && IsWindow(hWndAnswerBtn_)) {
            EnableWindow(hWndAnswerBtn_, enable_answer);
        }
    }

private:
    Role current_role_;
    HWND hWndAnswerEdit_ = nullptr;
    HWND hWndAnswerBtn_ = nullptr;
};