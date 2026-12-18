/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Translation table of the FOC monitor.
 *
 * English is the reference column.  An empty entry falls back to English,
 * which is used for purely technical tokens where no translation is useful.
 */

#include "fm_i18n.h"
#include "fm_types.h"
#include <stdio.h>
#include <string.h>

#define L(en, zh, tw, ja, ko, ru, fr, it) { en, zh, tw, ja, ko, ru, fr, it }

static const char *const s_text[FM_S_COUNT][FM_LANG_COUNT] = {
    [FM_S_APP_NAME]        = L("FOC Monitor", "FOC 监控", "FOC 監控", "FOC モニター", "FOC 모니터", "FOC Монитор", "FOC Monitor", "FOC Monitor"),
    [FM_S_APP_SUB]         = L("Dual motor drive", "双电机驱动", "雙電機驅動", "デュアルモータドライブ", "듀얼 모터 드라이브", "Привод двух двигателей", "Double entraînement", "Doppio azionamento"),

    [FM_S_OK]              = L("OK", "确定", "確定", "OK", "확인", "ОК", "OK", "OK"),
    [FM_S_CANCEL]          = L("Cancel", "取消", "取消", "キャンセル", "취소", "Отмена", "Annuler", "Annulla"),
    [FM_S_CLOSE]           = L("Close", "关闭", "關閉", "閉じる", "닫기", "Закрыть", "Fermer", "Chiudi"),
    [FM_S_APPLY]           = L("Apply", "应用", "套用", "適用", "적용", "Применить", "Appliquer", "Applica"),
    [FM_S_SAVE]            = L("Save", "保存", "儲存", "保存", "저장", "Сохранить", "Enregistrer", "Salva"),
    [FM_S_RESET]           = L("Reset", "复位", "復位", "リセット", "리셋", "Сброс", "Réinitialiser", "Reimposta"),
    [FM_S_DEFAULT]         = L("Default", "默认", "預設", "デフォルト", "기본값", "По умолчанию", "Défaut", "Predefinito"),
    [FM_S_RETRY]           = L("Retry", "重试", "重試", "再試行", "재시도", "Повторить", "Réessayer", "Riprova"),
    [FM_S_BACK]            = L("Back", "返回", "返回", "戻る", "뒤로", "Назад", "Retour", "Indietro"),
    [FM_S_ON]              = L("On", "开", "開", "オン", "켜짐", "Вкл", "Marche", "On"),
    [FM_S_OFF]             = L("Off", "关", "關", "オフ", "꺼짐", "Выкл", "Arrêt", "Off"),
    [FM_S_ENABLE]          = L("Enable", "使能", "使能", "有効", "활성", "Включить", "Activer", "Abilita"),
    [FM_S_DISABLE]         = L("Disable", "禁用", "禁用", "無効", "비활성", "Отключить", "Désactiver", "Disabilita"),
    [FM_S_YES]             = L("Yes", "是", "是", "はい", "예", "Да", "Oui", "Sì"),
    [FM_S_NO]              = L("No", "否", "否", "いいえ", "아니요", "Нет", "Non", "No"),
    [FM_S_NONE]            = L("None", "无", "無", "なし", "없음", "Нет", "Aucun", "Nessuno"),
    [FM_S_ALL]             = L("All", "全部", "全部", "すべて", "전체", "Все", "Tout", "Tutti"),
    [FM_S_START]           = L("Start", "启动", "啟動", "起動", "시작", "Пуск", "Démarrer", "Avvia"),
    [FM_S_STOP]            = L("Stop", "停止", "停止", "停止", "정지", "Стоп", "Arrêter", "Ferma"),
    [FM_S_PAUSE]           = L("Pause", "暂停", "暫停", "一時停止", "일시정지", "Пауза", "Pause", "Pausa"),
    [FM_S_RESUME]          = L("Resume", "继续", "繼續", "再開", "재개", "Продолжить", "Reprendre", "Riprendi"),
    [FM_S_CLEAR]           = L("Clear", "清除", "清除", "クリア", "지우기", "Очистить", "Effacer", "Cancella"),
    [FM_S_EDIT]            = L("Edit", "编辑", "編輯", "編集", "편집", "Изменить", "Modifier", "Modifica"),
    [FM_S_CONFIRM]         = L("Confirm", "确认", "確認", "確認", "확인", "Подтвердить", "Confirmer", "Conferma"),
    [FM_S_LOADING]         = L("Loading", "加载中", "載入中", "読み込み中", "로딩 중", "Загрузка", "Chargement", "Caricamento"),
    [FM_S_READY]           = L("Ready", "就绪", "就緒", "準備完了", "준비됨", "Готово", "Prêt", "Pronto"),
    [FM_S_ERROR]           = L("Error", "错误", "錯誤", "エラー", "오류", "Ошибка", "Erreur", "Errore"),
    [FM_S_WARNING]         = L("Warning", "警告", "警告", "警告", "경고", "Внимание", "Avertissement", "Avviso"),
    [FM_S_INFO]            = L("Info", "信息", "資訊", "情報", "정보", "Инфо", "Info", "Info"),
    [FM_S_SUCCESS]         = L("Success", "成功", "成功", "成功", "성공", "Успешно", "Succès", "Successo"),
    [FM_S_FAILED]          = L("Failed", "失败", "失敗", "失敗", "실패", "Ошибка", "Échec", "Fallito"),
    [FM_S_CONNECTED]       = L("Connected", "已连接", "已連線", "接続済み", "연결됨", "Подключено", "Connecté", "Connesso"),
    [FM_S_DISCONNECTED]    = L("Disconnected", "未连接", "未連線", "未接続", "연결 끊김", "Отключено", "Déconnecté", "Disconnesso"),
    [FM_S_CONNECTING]      = L("Connecting", "连接中", "連線中", "接続中", "연결 중", "Подключение", "Connexion", "Connessione"),
    [FM_S_OFFLINE]         = L("Offline", "离线", "離線", "オフライン", "오프라인", "Не в сети", "Hors ligne", "Offline"),
    [FM_S_ONLINE]          = L("Online", "在线", "線上", "オンライン", "온라인", "В сети", "En ligne", "Online"),
    [FM_S_MOTOR1]          = L("Motor 1", "电机 1", "電機 1", "モータ 1", "모터 1", "Двигатель 1", "Moteur 1", "Motore 1"),
    [FM_S_MOTOR2]          = L("Motor 2", "电机 2", "電機 2", "モータ 2", "모터 2", "Двигатель 2", "Moteur 2", "Motore 2"),
    [FM_S_SYSTEM]          = L("System", "系统", "系統", "システム", "시스템", "Система", "Système", "Sistema"),
    [FM_S_UNKNOWN]         = L("Unknown", "未知", "未知", "不明", "알 수 없음", "Неизвестно", "Inconnu", "Sconosciuto"),
    [FM_S_VALUE]           = L("Value", "数值", "數值", "値", "값", "Значение", "Valeur", "Valore"),
    [FM_S_MIN]             = L("Min", "最小", "最小", "最小", "최소", "Мин", "Min", "Min"),
    [FM_S_MAX]             = L("Max", "最大", "最大", "最大", "최대", "Макс", "Max", "Max"),
    [FM_S_RANGE]           = L("Range", "范围", "範圍", "範囲", "범위", "Диапазон", "Plage", "Intervallo"),
    [FM_S_GROUP]           = L("Group", "分组", "分組", "グループ", "그룹", "Группа", "Groupe", "Gruppo"),
    [FM_S_UNIT]            = L("Unit", "单位", "單位", "単位", "단위", "Ед.", "Unité", "Unità"),
    [FM_S_SECONDS]         = L("s", "秒", "秒", "秒", "초", "с", "s", "s"),
    [FM_S_MINUTES]         = L("min", "分", "分", "分", "분", "мин", "min", "min"),
    [FM_S_MS]              = L("ms", "毫秒", "毫秒", "ms", "ms", "мс", "ms", "ms"),
    [FM_S_PERCENT]         = L("%", "%", "%", "%", "%", "%", "%", "%"),

    [FM_S_TAB_DASH]        = L("Dashboard", "仪表盘", "儀表板", "ダッシュボード", "대시보드", "Панель", "Tableau", "Dashboard"),
    [FM_S_TAB_PARAMS]      = L("Parameters", "参数", "參數", "パラメータ", "파라미터", "Параметры", "Paramètres", "Parametri"),
    [FM_S_TAB_SCOPE]       = L("Scope", "示波器", "示波器", "オシロ", "오실로스코프", "Осциллограф", "Oscilloscope", "Oscilloscopio"),
    [FM_S_TAB_CONTROL]     = L("Control", "控制", "控制", "制御", "제어", "Управление", "Commande", "Controllo"),
    [FM_S_TAB_TEST]        = L("Self Test", "自检", "自檢", "自己診断", "자체 진단", "Самодиагн.", "Auto-test", "Autotest"),
    [FM_S_TAB_SETTINGS]    = L("Settings", "设置", "設定", "設定", "설정", "Настройки", "Réglages", "Impostazioni"),

    [FM_S_SPEED]           = L("Speed", "转速", "轉速", "速度", "속도", "Скорость", "Vitesse", "Velocità"),
    [FM_S_SPEED_REF]       = L("Target", "目标", "目標", "目標", "목표", "Задание", "Consigne", "Target"),
    [FM_S_TORQUE]          = L("Torque", "转矩", "轉矩", "トルク", "토크", "Момент", "Couple", "Coppia"),
    [FM_S_CURRENT]         = L("Current", "电流", "電流", "電流", "전류", "Ток", "Courant", "Corrente"),
    [FM_S_POWER]           = L("Power", "功率", "功率", "電力", "전력", "Мощность", "Puissance", "Potenza"),
    [FM_S_ANGLE]           = L("Angle", "角度", "角度", "角度", "각도", "Угол", "Angle", "Angolo"),
    [FM_S_STATE]           = L("State", "状态", "狀態", "状態", "상태", "Состояние", "État", "Stato"),
    [FM_S_FAULT]           = L("Fault", "故障", "故障", "故障", "고장", "Авария", "Défaut", "Guasto"),
    [FM_S_BUS_VOLT]        = L("Bus", "母线", "母線", "バス", "버스", "Шина", "Bus", "Bus"),
    [FM_S_SUPPLY]          = L("Supply", "电源", "電源", "電源", "전원", "Питание", "Alim.", "Aliment."),
    [FM_S_TEMP]            = L("Temp", "温度", "溫度", "温度", "온도", "Темп.", "Temp", "Temp"),
    [FM_S_UPTIME]          = L("Uptime", "运行时间", "運行時間", "稼働時間", "가동 시간", "Время работы", "Durée", "Marche"),
    [FM_S_LINK]            = L("Link", "链路", "鏈路", "リンク", "링크", "Связь", "Liaison", "Collegamento"),
    [FM_S_QUICK_START]     = L("Quick start", "快速启动", "快速啟動", "クイック起動", "빠른 시작", "Быстрый пуск", "Démarrage rapide", "Avvio rapido"),
    [FM_S_QUICK_STOP]      = L("Quick stop", "快速停止", "快速停止", "クイック停止", "빠른 정지", "Быстрый стоп", "Arrêt rapide", "Arresto rapido"),
    [FM_S_PHASE_CURRENT]   = L("Phase currents", "相电流", "相電流", "相電流", "상전류", "Фазные токи", "Courants de phase", "Correnti di fase"),
    [FM_S_TARGET_SPEED]    = L("Target speed", "目标转速", "目標轉速", "目標速度", "목표 속도", "Заданная скорость", "Vitesse cible", "Velocità target"),
    [FM_S_BOARD]           = L("Board", "板级", "板級", "ボード", "보드", "Плата", "Carte", "Scheda"),
    [FM_S_FIRMWARE]        = L("Firmware", "固件", "韌體", "ファームウェア", "펌웨어", "Прошивка", "Micrologiciel", "Firmware"),
    [FM_S_PROTOCOL]        = L("Protocol", "协议", "協議", "プロトコル", "프로토콜", "Протокол", "Protocole", "Protocollo"),
    [FM_S_NOMINAL]         = L("Nominal", "额定", "額定", "定格", "정격", "Номинал", "Nominal", "Nominale"),

    [FM_S_PARAMS]          = L("Parameters", "参数", "參數", "パラメータ", "파라미터", "Параметры", "Paramètres", "Parametri"),
    [FM_S_PARAM_ALL]       = L("All", "全部", "全部", "すべて", "전체", "Все", "Tout", "Tutti"),
    [FM_S_PARAM_BOARD]     = L("Board", "板级", "板級", "ボード", "보드", "Плата", "Carte", "Scheda"),
    [FM_S_PARAM_M1]        = L("Motor 1", "电机 1", "電機 1", "モータ 1", "모터 1", "Двигатель 1", "Moteur 1", "Motore 1"),
    [FM_S_PARAM_M2]        = L("Motor 2", "电机 2", "電機 2", "モータ 2", "모터 2", "Двигатель 2", "Moteur 2", "Motore 2"),
    [FM_S_PARAM_SYS]       = L("System", "系统", "系統", "システム", "시스템", "Система", "Système", "Sistema"),
    [FM_S_WRITE_FLASH]     = L("Write to flash", "写入 Flash", "寫入 Flash", "フラッシュへ保存", "플래시에 저장", "Записать в Flash", "Écrire en flash", "Scrivi in flash"),
    [FM_S_RELOAD_FLASH]    = L("Reload", "重新加载", "重新載入", "再読み込み", "다시 불러오기", "Перезагрузить", "Recharger", "Ricarica"),
    [FM_S_FACTORY_DEFAULT] = L("Factory defaults", "恢复出厂", "恢復出廠", "初期化", "공장 초기화", "Заводские настройки", "Réglages usine", "Impostazioni fabbrica"),
    [FM_S_UNSAVED_CHANGES] = L("Unsaved changes", "未保存", "未儲存", "未保存", "저장 안 됨", "Не сохранено", "Non enregistré", "Non salvato"),
    [FM_S_READ_ONLY]       = L("Read only", "只读", "唯讀", "読み取り専用", "읽기 전용", "Только чтение", "Lecture seule", "Sola lettura"),
    [FM_S_PARAM_ITEMS]     = L("%d items", "共 %d 项", "%d 項", "%d 項目", "%d개", "%d элем.", "%d éléments", "%d voci"),
    [FM_S_EDIT_PARAM]      = L("Edit parameter", "编辑参数", "編輯參數", "パラメータ編集", "파라미터 편집", "Изменить параметр", "Modifier le paramètre", "Modifica parametro"),
    [FM_S_ENTER_VALUE]     = L("Enter value", "输入数值", "輸入數值", "値を入力", "값 입력", "Введите значение", "Saisir la valeur", "Inserisci valore"),
    [FM_S_APPLIED]         = L("Applied", "已应用", "已套用", "適用済み", "적용됨", "Применено", "Appliqué", "Applicato"),
    [FM_S_OUT_OF_RANGE]    = L("Out of range", "超出范围", "超出範圍", "範囲外", "범위 초과", "Вне диапазона", "Hors plage", "Fuori intervallo"),
    [FM_S_SAVE_OK]         = L("Parameters saved", "参数已保存", "參數已儲存", "パラメータを保存しました", "파라미터 저장됨", "Параметры сохранены", "Paramètres enregistrés", "Parametri salvati"),
    [FM_S_SAVE_FAIL]       = L("Save failed", "保存失败", "儲存失敗", "保存失敗", "저장 실패", "Ошибка сохранения", "Échec de l'enregistrement", "Salvataggio fallito"),
    [FM_S_DEFAULTS_OK]     = L("Defaults loaded", "已恢复默认值", "已恢復預設值", "初期化しました", "기본값 적용됨", "Заводские значения восстановлены", "Valeurs usine chargées", "Valori predefiniti caricati"),
    [FM_S_RELOAD_OK]       = L("Reloaded from flash", "已从 Flash 重载", "已從 Flash 重載", "フラッシュから再読み込み", "플래시에서 다시 읽음", "Загружено из Flash", "Rechargé depuis la flash", "Ricarica da flash"),
    [FM_S_CONFIRM_DEFAULTS]= L("Restore factory defaults?", "恢复出厂设置？", "恢復出廠設定？", "初期化しますか？", "공장 초기화할까요?", "Восстановить заводские настройки?", "Restaurer les réglages usine ?", "Ripristinare i valori di fabbrica?"),
    [FM_S_CONFIRM_RESET]   = L("Restart the drive board?", "重启驱动板？", "重啟驅動板？", "ドライブ基板を再起動しますか？", "드라이브 보드를 재시작할까요?", "Перезапустить плату привода?", "Redémarrer la carte ?", "Riavviare la scheda?"),
    [FM_S_STOP_MOTORS_FIRST]=L("Stop both motors first", "请先停止两台电机", "請先停止兩台電機", "先に両モータを停止してください", "먼저 두 모터를 정지하세요", "Сначала остановите двигатели", "Arrêtez d'abord les moteurs", "Ferma prima i motori"),

    [FM_S_SCOPE]           = L("Scope", "示波器", "示波器", "オシロスコープ", "오실로스코프", "Осциллограф", "Oscilloscope", "Oscilloscopio"),
    [FM_S_LIVE]            = L("Live", "实时", "即時", "リアルタイム", "실시간", "Реальное время", "Temps réel", "Tempo reale"),
    [FM_S_CAPTURE]         = L("Capture", "捕获", "擷取", "キャプチャ", "캡처", "Захват", "Capture", "Acquisisci"),
    [FM_S_FREEZE]          = L("Freeze", "冻结", "凍結", "フリーズ", "고정", "Стоп-кадр", "Figer", "Blocca"),
    [FM_S_RUNNING]         = L("Running", "运行中", "運行中", "実行中", "실행 중", "Выполняется", "En cours", "In esecuzione"),
    [FM_S_CHANNELS]        = L("Channels", "通道", "通道", "チャンネル", "채널", "Каналы", "Voies", "Canali"),
    [FM_S_TIME_BASE]       = L("Time base", "时基", "時基", "時間軸", "시간축", "Развёртка", "Base de temps", "Base tempi"),
    [FM_S_AUTO_SCALE]      = L("Auto scale", "自动缩放", "自動縮放", "自動スケール", "자동 스케일", "Автомасштаб", "Échelle auto", "Scala auto"),
    [FM_S_CLEAR_WAVE]      = L("Clear", "清除", "清除", "クリア", "지우기", "Очистить", "Effacer", "Cancella"),
    [FM_S_SAMPLE_RATE]     = L("Sample rate", "采样率", "取樣率", "サンプルレート", "샘플레이트", "Частота выборки", "Fréq. échant.", "Freq. campioni"),
    [FM_S_SAMPLES]         = L("Samples", "采样点", "取樣點", "サンプル数", "샘플 수", "Отсчёты", "Échantillons", "Campioni"),
    [FM_S_DECIMATION]      = L("Decimation", "分频", "分頻", "間引き", "분주", "Децимация", "Décimation", "Decimazione"),
    [FM_S_CAPTURE_START]   = L("Start capture", "开始捕获", "開始擷取", "キャプチャ開始", "캡처 시작", "Начать захват", "Lancer capture", "Avvia acquisizione"),
    [FM_S_CAPTURING]       = L("Capturing...", "捕获中...", "擷取中...", "キャプチャ中...", "캡처 중...", "Захват...", "Capture...", "Acquisizione..."),
    [FM_S_WAVEFORM]        = L("Waveform", "波形", "波形", "波形", "파형", "Осциллограмма", "Forme d'onde", "Forma d'onda"),
    [FM_S_CURSOR]          = L("Cursor", "游标", "游標", "カーソル", "커서", "Курсор", "Curseur", "Cursore"),
    [FM_S_SCALE]           = L("Scale", "缩放", "縮放", "スケール", "스케일", "Масштаб", "Échelle", "Scala"),
    [FM_S_WINDOW]          = L("Window", "窗口", "視窗", "ウィンドウ", "창", "Окно", "Fenêtre", "Finestra"),

    [FM_S_CONTROL]         = L("Control", "控制", "控制", "制御", "제어", "Управление", "Commande", "Controllo"),
    [FM_S_MODE]            = L("Mode", "模式", "模式", "モード", "모드", "Режим", "Mode", "Modo"),
    [FM_S_MODE_IF]         = L("IF open loop", "IF 开环", "IF 開環", "IF オープンループ", "IF 오픈루프", "IF разомкнутый", "IF boucle ouverte", "IF anello aperto"),
    [FM_S_MODE_VF]         = L("VF open loop", "VF 开环", "VF 開環", "VF オープンループ", "VF 오픈루프", "VF разомкнутый", "VF boucle ouverte", "VF anello aperto"),
    [FM_S_MODE_COAST]      = L("Coast", "滑行", "滑行", "コースト", "코스트", "Выбег", "Roue libre", "Inerzia"),
    [FM_S_MODE_DQ]         = L("DQ open loop", "DQ 开环", "DQ 開環", "DQ オープンループ", "DQ 오픈루프", "DQ разомкнутый", "DQ boucle ouverte", "DQ anello aperto"),
    [FM_S_MODE_CURRENT]    = L("Current loop", "电流环", "電流環", "電流ループ", "전류 루프", "Контур тока", "Boucle courant", "Anello corrente"),
    [FM_S_MODE_SPEED]      = L("Speed loop", "速度环", "速度環", "速度ループ", "속도 루프", "Контур скорости", "Boucle vitesse", "Anello velocità"),
    [FM_S_MODE_POSITION]   = L("Position loop", "位置环", "位置環", "位置ループ", "위치 루프", "Контур положения", "Boucle position", "Anello posizione"),
    [FM_S_MODE_DESC_IF]    = L("Fixed Iq with a ramped electrical angle. No position feedback needed.", "固定 Iq，电角度斜坡上升，无需位置反馈。", "固定 Iq，電角度斜坡上升，無需位置回饋。", "固定 Iq と電角スロープ。位置帰還不要。", "고정 Iq와 전기각 램프. 위치 피드백 불필요.", "Фиксированный Iq с разгоном угла. Обратная связь не нужна.", "Iq fixe avec angle électrique en rampe. Sans retour de position.", "Iq fisso con angolo elettrico a rampa. Nessun feedback di posizione."),
    [FM_S_MODE_DESC_VF]    = L("Voltage versus frequency ramp, current loop bypassed.", "电压频率斜坡，绕过电流环。", "電壓頻率斜坡，繞過電流環。", "V/f スロープ。電流ループは使用しません。", "V/f 램프, 전류 루프 우회.", "Разгон V/f, контур тока обходится.", "Rampe U/f, boucle de courant contournée.", "Rampa V/f, anello di corrente escluso."),
    [FM_S_MODE_DESC_COAST] = L("All low side switches on: the winding is shorted.", "三相下桥全通，绕组短路制动。", "三相下橋全通，繞組短路制動。", "下側全オンで巻線を短絡します。", "하단 스위치 전부 온: 권선 단락.", "Все нижние ключи включены: обмотка замкнута.", "Tous les interrupteurs bas côté fermés : enroulement en court-circuit.", "Tutti gli switch low side chiusi: avvolgimento in corto."),
    [FM_S_MODE_DESC_DQ]    = L("Fixed Id and Iq at a ramped angle.", "固定 Id/Iq，角度斜坡。", "固定 Id/Iq，角度斜坡。", "固定 Id/Iq と角度スロープ。", "고정 Id/Iq와 각도 램프.", "Фиксированные Id/Iq с разгоном угла.", "Id/Iq fixes avec angle en rampe.", "Id/Iq fissi con angolo a rampa."),
    [FM_S_MODE_DESC_CURRENT]=L("Id/Iq closed loop, angle from the position source.", "Id/Iq 闭环，角度来自位置源。", "Id/Iq 閉環，角度來自位置源。", "Id/Iq 閉ループ。角度は位置源から。", "Id/Iq 폐루프, 위치 소스 각도.", "Замкнутый контур Id/Iq, угол от датчика.", "Boucle fermée Id/Iq, angle selon la source.", "Anello chiuso Id/Iq, angolo dalla sorgente."),
    [FM_S_MODE_DESC_SPEED] = L("Speed PI generates Iq, current loop closed.", "速度环 PI 生成 Iq，电流环闭环。", "速度環 PI 生成 Iq，電流環閉環。", "速度 PI が Iq を生成。電流ループ閉。", "속도 PI가 Iq 생성, 전류 루프 폐루프.", "PI скорости формирует Iq, контур тока замкнут.", "Le PI vitesse génère Iq, boucle courant fermée.", "Il PI velocità genera Iq, anello corrente chiuso."),
    [FM_S_MODE_DESC_POSITION]=L("Position P generates the speed target.", "位置 P 生成速度目标。", "位置 P 生成速度目標。", "位置 P が速度目標を生成。", "위치 P가 속도 목표 생성.", "P положения формирует задание скорости.", "Le P position génère la consigne de vitesse.", "Il P posizione genera il target di velocità."),
    [FM_S_TARGET]          = L("Target", "目标", "目標", "目標", "목표", "Задание", "Consigne", "Obiettivo"),
    [FM_S_SET_SPEED]       = L("Set speed", "设定转速", "設定轉速", "速度設定", "속도 설정", "Задать скорость", "Régler vitesse", "Imposta velocità"),
    [FM_S_SET_TORQUE]      = L("Set torque", "设定转矩", "設定轉矩", "トルク設定", "토크 설정", "Задать момент", "Régler couple", "Imposta coppia"),
    [FM_S_SET_POSITION]    = L("Set position", "设定位置", "設定位置", "位置設定", "위치 설정", "Задать позицию", "Régler position", "Imposta posizione"),
    [FM_S_POS_TARGET]      = L("Position target", "位置目标", "位置目標", "位置目標", "위치 목표", "Цель позиции", "Position cible", "Posizione target"),
    [FM_S_HOLD_HERE]       = L("Hold here", "原地保持", "原地保持", "現在位置を保持", "현재 위치 유지", "Удерживать здесь", "Maintenir ici", "Mantieni qui"),
    [FM_S_CLEAR_FAULT]     = L("Clear fault", "清除故障", "清除故障", "故障クリア", "고장 초기화", "Сбросить аварию", "Effacer défaut", "Azzera guasto"),
    [FM_S_MOTOR_ENABLE]    = L("Motor enable", "电机使能", "電機使能", "モータ有効", "모터 활성", "Разрешение двигателя", "Autoriser moteur", "Abilita motore"),
    [FM_S_DIRECTION]       = L("Direction", "方向", "方向", "方向", "방향", "Направление", "Sens", "Direzione"),
    [FM_S_CW]              = L("CW", "正转", "正轉", "正転", "정회전", "Вперёд", "Horaire", "Orario"),
    [FM_S_CCW]             = L("CCW", "反转", "反轉", "逆転", "역회전", "Назад", "Antihoraire", "Antiorario"),
    [FM_S_FORWARD]         = L("Forward", "正向", "正向", "正方向", "정방향", "Вперёд", "Avant", "Avanti"),
    [FM_S_REVERSE]         = L("Reverse", "反向", "反向", "逆方向", "역방향", "Назад", "Arrière", "Indietro"),
    [FM_S_STOPPED]         = L("Stopped", "已停止", "已停止", "停止", "정지됨", "Остановлен", "Arrêté", "Fermo"),
    [FM_S_APPLY_TARGET]    = L("Apply target", "应用目标", "套用目標", "目標を適用", "목표 적용", "Применить задание", "Appliquer consigne", "Applica target"),
    [FM_S_CMD_REJECTED]    = L("Command rejected", "命令被拒绝", "命令被拒絕", "コマンド拒否", "명령 거부됨", "Команда отклонена", "Commande refusée", "Comando rifiutato"),
    [FM_S_CMD_SENT]        = L("Command sent", "命令已发送", "命令已送出", "コマンド送信済み", "명령 전송됨", "Команда отправлена", "Commande envoyée", "Comando inviato"),
    [FM_S_ACTUAL]          = L("Actual", "实际", "實際", "実測", "실측", "Факт", "Réel", "Reale"),
    [FM_S_POS_OPEN]        = L("Open loop", "开环", "開環", "オープンループ", "오픈루프", "Разомкнутый", "Boucle ouverte", "Anello aperto"),
    [FM_S_POS_HALL]        = L("Hall", "霍尔", "霍爾", "ホール", "홀", "Холл", "Hall", "Hall"),
    [FM_S_POS_ENCODER]     = L("Encoder", "编码器", "編碼器", "エンコーダ", "엔코더", "Энкодер", "Encodeur", "Encoder"),
    [FM_S_POS_SRC]         = L("Position source", "位置源", "位置源", "位置ソース", "위치 소스", "Источник положения", "Source de position", "Sorgente posizione"),

    [FM_S_SELFTEST]        = L("Self Test", "自检", "自檢", "自己診断", "자체 진단", "Самодиагностика", "Auto-test", "Autotest"),
    [FM_S_TEST_START]      = L("Start test", "开始自检", "開始自檢", "テスト開始", "테스트 시작", "Начать тест", "Démarrer test", "Avvia test"),
    [FM_S_TEST_ABORT]      = L("Abort", "终止", "終止", "中止", "중단", "Прервать", "Interrompre", "Interrompi"),
    [FM_S_TEST_PROGRESS]   = L("Progress", "进度", "進度", "進捗", "진행률", "Прогресс", "Progression", "Avanzamento"),
    [FM_S_TEST_LOG]        = L("Log", "日志", "日誌", "ログ", "로그", "Журнал", "Journal", "Registro"),
    [FM_S_TEST_RESULT]     = L("Result", "结果", "結果", "結果", "결과", "Результат", "Résultat", "Risultato"),
    [FM_S_TEST_LINK]       = L("Link", "通信", "通訊", "通信", "통신", "Связь", "Liaison", "Collegamento"),
    [FM_S_TEST_BOARD]      = L("Board", "板级", "板級", "ボード", "보드", "Плата", "Carte", "Scheda"),
    [FM_S_TEST_SENSE]      = L("Analog front end", "模拟前端", "類比前端", "アナログ部", "아날로그 프런트엔드", "Аналоговый вход", "Entrée analogique", "Front-end analogico"),
    [FM_S_TEST_ZERO]       = L("Current zero", "电流零点", "電流零點", "電流ゼロ点", "전류 영점", "Нуль тока", "Zéro courant", "Zero corrente"),
    [FM_S_TEST_HOLD_P]     = L("Hold +Id", "正向 Id 保持", "正向 Id 保持", "+Id 保持", "+Id 유지", "Удержание +Id", "Maintien +Id", "Mantenimento +Id"),
    [FM_S_TEST_HOLD_N]     = L("Hold -Id", "反向 Id 保持", "反向 Id 保持", "-Id 保持", "-Id 유지", "Удержание -Id", "Maintien -Id", "Mantenimento -Id"),
    [FM_S_TEST_HOLD_Q]     = L("Hold +Iq", "正向 Iq 保持", "正向 Iq 保持", "+Iq 保持", "+Iq 유지", "Удержание +Iq", "Maintien +Iq", "Mantenimento +Iq"),
    [FM_S_TEST_SPIN]       = L("Open-loop 1 rev", "开环一转", "開環一圈", "開ループ1回転", "오픈루프 1회전", "Разомкнутый 1 об.", "Boucle ouverte 1 tour", "Anello aperto 1 giro"),
    [FM_S_TEST_FEEDBACK]   = L("Encoder / Hall", "编码器/霍尔", "編碼器/霍爾", "エンコーダ/ホール", "엔코더/홀", "Энкодер/Холл", "Encodeur/Hall", "Encoder/Hall"),
    [FM_S_TEST_SUMMARY]    = L("Summary", "总结", "總結", "まとめ", "요약", "Итог", "Résumé", "Riepilogo"),
    [FM_S_PASS]            = L("Passed", "通过", "通過", "合格", "통과", "Пройден", "Réussi", "Superato"),
    [FM_S_FAIL]            = L("Failed", "失败", "失敗", "不合格", "실패", "Провален", "Échoué", "Fallito"),
    [FM_S_SKIP]            = L("Skipped", "跳过", "跳過", "スキップ", "건너뜀", "Пропущен", "Ignoré", "Saltato"),
    [FM_S_PENDING]         = L("Pending", "等待", "等待", "待機", "대기", "Ожидание", "En attente", "In attesa"),
    [FM_S_ROTOR_POS]       = L("Rotor position", "转子位置", "轉子位置", "ロータ位置", "로터 위치", "Положение ротора", "Position rotor", "Posizione rotore"),
    [FM_S_FIELD_DIR]       = L("Field direction", "磁场方向", "磁場方向", "磁界方向", "자계 방향", "Направление поля", "Champ", "Campo"),
    [FM_S_HALL_SECTOR]     = L("Hall sector", "霍尔扇区", "霍爾扇區", "ホールセクタ", "홀 섹터", "Сектор Холла", "Secteur Hall", "Settore Hall"),
    [FM_S_ENCODER]         = L("Encoder", "编码器", "編碼器", "エンコーダ", "엔코더", "Энкодер", "Encodeur", "Encoder"),
    [FM_S_ENC_DELTA]       = L("Encoder delta", "编码器增量", "編碼器增量", "エンコーダ増分", "엔코더 증분", "Приращение энкодера", "Delta encodeur", "Delta encoder"),
    [FM_S_SPEED_RPM]       = L("Speed (rpm)", "转速 (rpm)", "轉速 (rpm)", "速度 (rpm)", "속도 (rpm)", "Скорость (об/мин)", "Vitesse (tr/min)", "Velocità (rpm)"),
    [FM_S_PEAK_IQ]        = L("Peak Iq", "峰值 Iq", "峰值 Iq", "ピーク Iq", "피크 Iq", "Пик Iq", "Iq crête", "Iq di picco"),
    [FM_S_MEASURED]        = L("Measured", "实测", "實測", "実測", "실측", "Измерено", "Mesuré", "Misurato"),
    [FM_S_TEST_PASSED]     = L("Self test passed", "自检通过", "自檢通過", "自己診断合格", "자체 진단 통과", "Самодиагностика пройдена", "Auto-test réussi", "Autotest superato"),
    [FM_S_TEST_FAILED]     = L("Self test failed", "自检失败", "自檢失敗", "自己診断不合格", "자체 진단 실패", "Самодиагностика не пройдена", "Auto-test échoué", "Autotest fallito"),
    [FM_S_TEST_ABORTED]    = L("Self test aborted", "自检已终止", "自檢已終止", "自己診断を中止しました", "자체 진단 중단됨", "Самодиагностика прервана", "Auto-test interrompu", "Autotest interrotto"),
    [FM_S_TEST_COMPLETE]   = L("Self test complete", "自检完成", "自檢完成", "自己診断完了", "자체 진단 완료", "Самодиагностика завершена", "Auto-test terminé", "Autotest completato"),
    [FM_S_TEST_HINT]       = L("The drive must be idle and the motor free to turn. Keep clear of the shaft.", "驱动板需处于空闲状态，电机可自由转动。请远离转轴。", "驅動板需處於空閒狀態，電機可自由轉動。請遠離轉軸。", "ドライブは停止状態で、モータは自由に回せる必要があります。シャフトに注意。", "드라이브가 정지 상태이고 모터가 자유롭게 회전할 수 있어야 합니다. 축에 주의하세요.", "Привод должен быть остановлен, вал свободен. Не касайтесь вала.", "La carte doit être à l'arrêt et le moteur libre de tourner. Attention à l'arbre.", "La scheda deve essere ferma e il motore libero di girare. Attenzione all'albero."),
    [FM_S_DYNAMIC_MODEL]   = L("Dynamic model", "动态示意", "動態示意", "動的モデル", "동적 모델", "Динамическая модель", "Modèle dynamique", "Modello dinamico"),
    [FM_S_LIVE_VALUES]     = L("Live values", "实时值", "即時值", "実測値", "실시간 값", "Текущие значения", "Valeurs temps réel", "Valori live"),

    [FM_S_SETTINGS]        = L("Settings", "设置", "設定", "設定", "설정", "Настройки", "Réglages", "Impostazioni"),
    [FM_S_DISPLAY]         = L("Display", "显示", "顯示", "表示", "디스플레이", "Дисплей", "Affichage", "Display"),
    [FM_S_BRIGHTNESS]      = L("Brightness", "亮度", "亮度", "明るさ", "밝기", "Яркость", "Luminosité", "Luminosità"),
    [FM_S_SLEEP_TIME]      = L("Sleep timeout", "休眠时间", "休眠時間", "スリープ時間", "절전 시간", "Сон", "Veille", "Standby"),
    [FM_S_ORIENTATION]     = L("Orientation", "显示方向", "顯示方向", "表示方向", "화면 방향", "Ориентация", "Orientation", "Orientamento"),
    [FM_S_PORTRAIT]        = L("Portrait", "竖屏", "直式", "縦", "세로", "Портрет", "Portrait", "Verticale"),
    [FM_S_LANDSCAPE]       = L("Landscape", "横屏", "橫式", "横", "가로", "Ландшафт", "Paysage", "Orizzontale"),
    [FM_S_ROTATE]          = L("Rotate", "旋转", "旋轉", "回転", "회전", "Поворот", "Rotation", "Rotazione"),
    [FM_S_FONT_SIZE]       = L("Font size", "字体大小", "字體大小", "文字サイズ", "글꼴 크기", "Размер шрифта", "Taille de police", "Dimensione testo"),
    [FM_S_FONT_SMALL]      = L("Small", "小", "小", "小", "작게", "Малый", "Petit", "Piccolo"),
    [FM_S_FONT_NORMAL]     = L("Normal", "标准", "標準", "標準", "보통", "Обычный", "Normal", "Normale"),
    [FM_S_FONT_LARGE]      = L("Large", "大", "大", "大", "크게", "Крупный", "Grand", "Grande"),
    [FM_S_THEME]           = L("Theme", "主题", "主題", "テーマ", "테마", "Тема", "Thème", "Tema"),
    [FM_S_LANGUAGE]        = L("Language", "语言", "語言", "言語", "언어", "Язык", "Langue", "Lingua"),
    [FM_S_DEVICE]          = L("Device", "设备", "裝置", "デバイス", "장치", "Устройство", "Appareil", "Dispositivo"),
    [FM_S_BAUD_RATE]       = L("Baud rate", "波特率", "波特率", "ボーレート", "보드레이트", "Скорость порта", "Débit", "Baud rate"),
    [FM_S_ABOUT]           = L("About", "关于", "關於", "情報", "정보", "О программе", "À propos", "Informazioni"),
    [FM_S_FIRMWARE_VERSION]= L("Firmware", "固件版本", "韌體版本", "ファームウェア", "펌웨어", "Прошивка", "Micrologiciel", "Firmware"),
    [FM_S_BUILD_TIME]      = L("Build", "编译时间", "編譯時間", "ビルド", "빌드", "Сборка", "Compilation", "Build"),
    [FM_S_MCU]             = L("MCU", "主控", "主控", "MCU", "MCU", "МК", "MCU", "MCU"),
    [FM_S_SCREEN]          = L("Screen", "屏幕", "螢幕", "画面", "화면", "Экран", "Écran", "Schermo"),
    [FM_S_RESOLUTION]      = L("Resolution", "分辨率", "解析度", "解像度", "해상도", "Разрешение", "Résolution", "Risoluzione"),
    [FM_S_LINK_STATS]      = L("Link statistics", "链路统计", "鏈路統計", "通信統計", "링크 통계", "Статистика связи", "Statistiques liaison", "Statistiche collegamento"),
    [FM_S_FRAMES_RX]       = L("Frames RX", "接收帧", "接收幀", "受信フレーム", "수신 프레임", "Кадров принято", "Trames RX", "Frame RX"),
    [FM_S_FRAMES_TX]       = L("Frames TX", "发送帧", "發送幀", "送信フレーム", "송신 프레임", "Кадров передано", "Trames TX", "Frame TX"),
    [FM_S_CRC_ERRORS]      = L("CRC errors", "CRC 错误", "CRC 錯誤", "CRC エラー", "CRC 오류", "Ошибки CRC", "Erreurs CRC", "Errori CRC"),
    [FM_S_TIMEOUTS]        = L("Timeouts", "超时", "逾時", "タイムアウト", "시간 초과", "Таймауты", "Délais dépassés", "Timeout"),
    [FM_S_RECONNECTS]      = L("Reconnects", "重连", "重連", "再接続", "재연결", "Переподключения", "Reconnexions", "Riconnessioni"),
    [FM_S_RESET_DEVICE]    = L("Restart device", "重启设备", "重啟裝置", "デバイス再起動", "장치 재시작", "Перезапустить устройство", "Redémarrer l'appareil", "Riavvia dispositivo"),
    [FM_S_SETTINGS_SAVED]  = L("Settings saved", "设置已保存", "設定已儲存", "設定を保存しました", "설정 저장됨", "Настройки сохранены", "Réglages enregistrés", "Impostazioni salvate"),
    [FM_S_SAVED_AUTO]      = L("Changes are saved automatically", "修改后自动保存", "修改後自動儲存", "変更は自動保存されます", "변경 사항은 자동 저장됩니다", "Изменения сохраняются автоматически", "Les modifications sont enregistrées automatiquement", "Le modifiche vengono salvate automaticamente"),
    [FM_S_RESTORE_DEFAULTS]= L("Restore defaults", "恢复默认", "恢復預設", "初期化", "기본값 복원", "Сбросить настройки", "Rétablir défauts", "Ripristina default"),
    [FM_S_THEME_DARK]      = L("Dark", "深色", "深色", "ダーク", "다크", "Тёмная", "Sombre", "Scuro"),
    [FM_S_THEME_LIGHT]     = L("Light", "浅色", "淺色", "ライト", "라이트", "Светлая", "Clair", "Chiaro"),
    [FM_S_THEME_OCEAN]     = L("Ocean", "海洋", "海洋", "オーシャン", "오션", "Океан", "Océan", "Oceano"),
    [FM_S_THEME_FOREST]    = L("Forest", "森林", "森林", "フォレスト", "포레스트", "Лес", "Forêt", "Foresta"),
    [FM_S_THEME_SUNSET]    = L("Sunset", "日落", "日落", "サンセット", "선셋", "Закат", "Coucher", "Tramonto"),
    [FM_S_THEME_VIOLET]    = L("Violet", "紫罗兰", "紫羅蘭", "バイオレット", "바이올렛", "Фиолетовая", "Violet", "Viola"),

    [FM_S_ABOUT_TEXT]      = L("Dual motor FOC monitoring and tuning terminal for the AT32F435 FOC_FAN drive board.", "用于 AT32F435 FOC_FAN 驱动板的双电机 FOC 监控与调试终端。", "用於 AT32F435 FOC_FAN 驅動板的雙電機 FOC 監控與調試終端。", "AT32F435 FOC_FAN ドライブ基板用デュアルモータ FOC モニター。", "AT32F435 FOC_FAN 드라이브 보드용 듀얼 모터 FOC 모니터.", "Терминал мониторинга и настройки двух двигателей для платы AT32F435 FOC_FAN.", "Terminal de supervision et réglage double moteur FOC pour la carte AT32F435 FOC_FAN.", "Terminale di monitoraggio e taratura FOC doppio motore per la scheda AT32F435 FOC_FAN."),
    [FM_S_CREDITS]         = L("UI: ArtInChip Luban-Lite / LVGL 9.1", "界面：ArtInChip Luban-Lite / LVGL 9.1", "介面：ArtInChip Luban-Lite / LVGL 9.1", "UI: ArtInChip Luban-Lite / LVGL 9.1", "UI: ArtInChip Luban-Lite / LVGL 9.1", "UI: ArtInChip Luban-Lite / LVGL 9.1", "UI : ArtInChip Luban-Lite / LVGL 9.1", "UI: ArtInChip Luban-Lite / LVGL 9.1"),
    [FM_S_LICENSE]         = L("Apache-2.0", "Apache-2.0", "Apache-2.0", "Apache-2.0", "Apache-2.0", "Apache-2.0", "Apache-2.0", "Apache-2.0"),
    [FM_S_PRODUCT]         = L("FOC_FAN dual axis drive", "FOC_FAN 双轴驱动器", "FOC_FAN 雙軸驅動器", "FOC_FAN デュアル軸ドライブ", "FOC_FAN 듀얼 축 드라이브", "FOC_FAN двухосевой привод", "Entraînement bi-axe FOC_FAN", "Azionamento bi-assiale FOC_FAN"),

    [FM_S_ST_IDLE]         = L("Idle", "空闲", "空閒", "待機", "대기", "Простой", "Repos", "Inattivo"),
    [FM_S_ST_ALIGN]        = L("Align", "对齐", "對齊", "整列", "정렬", "Выравнивание", "Alignement", "Allineamento"),
    [FM_S_ST_RUN]          = L("Run", "运行", "運行", "運転", "운전", "Работа", "Marche", "Marcia"),
    [FM_S_ST_STOP]         = L("Stop", "停止", "停止", "停止", "정지", "Останов", "Arrêt", "Arresto"),
    [FM_S_ST_FAULT]        = L("Fault", "故障", "故障", "故障", "고장", "Авария", "Défaut", "Guasto"),
    [FM_S_ST_OLTEST]       = L("OL test", "开环测试", "開環測試", "開ループ試験", "오픈루프 시험", "Тест разомкнутого", "Test boucle ouverte", "Test anello aperto"),
    [FM_S_ST_HOLD]         = L("Hold", "定角保持", "定角保持", "保持", "유지", "Удержание", "Maintien", "Mantenimento"),
    [FM_S_FAULT_OC]        = L("Over current", "过流", "過流", "過電流", "과전류", "Перегрузка по току", "Surcourant", "Sovracorrente"),
    [FM_S_FAULT_OV]        = L("Over voltage", "过压", "過壓", "過電圧", "과전압", "Перенапряжение", "Surtension", "Sovratensione"),
    [FM_S_FAULT_UV]        = L("Under voltage", "欠压", "欠壓", "低電圧", "저전압", "Пониженное напряжение", "Sous-tension", "Sottotensione"),
    [FM_S_FAULT_OT]        = L("Over temperature", "过温", "過溫", "過温度", "과열", "Перегрев", "Surchauffe", "Sovratemperatura"),
    [FM_S_FAULT_HALL]      = L("Hall", "霍尔", "霍爾", "ホール", "홀", "Холл", "Hall", "Hall"),
    [FM_S_FAULT_ENC]       = L("Encoder", "编码器", "編碼器", "エンコーダ", "엔코더", "Энкодер", "Encodeur", "Encoder"),
    [FM_S_FAULT_HW]        = L("Hardware", "硬件", "硬體", "ハードウェア", "하드웨어", "Аппаратная", "Matériel", "Hardware"),
    [FM_S_FAULT_START]     = L("Start", "启动", "啟動", "起動", "시작", "Пуск", "Démarrage", "Avvio"),
    [FM_S_FAULT_PARAM]     = L("Parameter", "参数", "參數", "パラメータ", "파라미터", "Параметр", "Paramètre", "Parametro"),

    [FM_S_TOAST_CONNECTED] = L("Drive board connected", "驱动板已连接", "驅動板已連接", "ドライブ基板に接続しました", "드라이브 보드 연결됨", "Плата привода подключена", "Carte connectée", "Scheda connessa"),
    [FM_S_TOAST_LOST]      = L("Drive board disconnected", "驱动板连接断开", "驅動板連接斷開", "ドライブ基板との接続が切れました", "드라이브 보드 연결 끊김", "Плата привода отключена", "Carte déconnectée", "Scheda disconnessa"),
    [FM_S_TOAST_SAVED]     = L("Parameters written to flash", "参数已写入 Flash", "參數已寫入 Flash", "フラッシュに保存しました", "플래시에 저장됨", "Параметры записаны в Flash", "Paramètres écrits en flash", "Parametri scritti in flash"),
    [FM_S_TOAST_SAVE_FAIL] = L("Flash write failed", "Flash 写入失败", "Flash 寫入失敗", "フラッシュ保存に失敗", "플래시 저장 실패", "Ошибка записи Flash", "Échec écriture flash", "Scrittura flash fallita"),
    [FM_S_TOAST_DEFAULTS]  = L("Factory defaults loaded", "已加载出厂设置", "已載入出廠設定", "初期値を読み込みました", "공장 초기값 로드됨", "Заводские настройки загружены", "Réglages usine chargés", "Valori di fabbrica caricati"),
    [FM_S_TOAST_RELOADED]  = L("Parameters reloaded", "参数已重新加载", "參數已重新載入", "パラメータを再読み込みしました", "파라미터 다시 불러옴", "Параметры перезагружены", "Paramètres rechargés", "Parametri ricaricati"),
    [FM_S_TOAST_SET_FAILED]= L("Parameter rejected", "参数被拒绝", "參數被拒絕", "パラメータが拒否されました", "파라미터 거부됨", "Параметр отклонён", "Paramètre refusé", "Parametro rifiutato"),
    [FM_S_TOAST_CMD_FAILED]= L("Command rejected", "命令被拒绝", "命令被拒絕", "コマンドが拒否されました", "명령 거부됨", "Команда отклонена", "Commande refusée", "Comando rifiutato"),
    [FM_S_TOAST_WRITE_BLOCKED]=L("Stop both motors before writing to flash", "写入 Flash 前请先停止两台电机", "寫入 Flash 前請先停止兩台電機", "書き込み前に両モータを停止してください", "플래시 저장 전 두 모터를 정지하세요", "Перед записью остановите двигатели", "Arrêtez les moteurs avant d'écrire", "Ferma i motori prima di scrivere"),
    [FM_S_TOAST_CAPTURE_DONE]=L("Capture complete", "捕获完成", "擷取完成", "キャプチャ完了", "캡처 완료", "Захват завершён", "Capture terminée", "Acquisizione completata"),
    [FM_S_TOAST_TEST_DONE] = L("Self test finished", "自检结束", "自檢結束", "自己診断が終了しました", "자체 진단 종료", "Самодиагностика завершена", "Auto-test terminé", "Autotest terminato"),

    [FM_S_IMMEDIATE]       = L("Immediate", "立即", "立即", "即時", "즉시", "Сразу", "Immédiat", "Immediato"),
    [FM_S_VALUE_HINT]      = L("Tap a value to edit", "点击数值进行修改", "點擊數值進行修改", "値をタップして編集", "값을 눌러 편집", "Нажмите значение для редактирования", "Touchez une valeur pour la modifier", "Tocca un valore per modificarlo"),
    [FM_S_NO_DATA]         = L("No data", "无数据", "無資料", "データなし", "데이터 없음", "Нет данных", "Aucune donnée", "Nessun dato"),
    [FM_S_NO_PARAMS]       = L("No parameters", "暂无参数", "尚無參數", "パラメータなし", "파라미터 없음", "Нет параметров", "Aucun paramètre", "Nessun parametro"),
    [FM_S_SELECT_MOTOR]    = L("Select motor", "选择电机", "選擇電機", "モータ選択", "모터 선택", "Выбор двигателя", "Choisir moteur", "Seleziona motore"),
    [FM_S_TAP_TO_EDIT]     = L("Tap to edit", "点击编辑", "點擊編輯", "タップして編集", "눌러 편집", "Нажмите для редактирования", "Toucher pour modifier", "Tocca per modificare"),
    [FM_S_BOARD_FAULT]     = L("Board fault", "板级故障", "板級故障", "ボード故障", "보드 고장", "Неисправность платы", "Défaut carte", "Guasto scheda"),
    [FM_S_ADC]             = L("ADC", "ADC", "ADC", "ADC", "ADC", "АЦП", "ADC", "ADC"),
    [FM_S_SENSE]           = L("Analog front end", "模拟前端", "類比前端", "アナログ部", "아날로그 프런트엔드", "Аналоговый вход", "Entrée analogique", "Front-end analogico"),
    [FM_S_PIN_VOLT]        = L("Pin voltages", "引脚电压", "引腳電壓", "ピン電圧", "핀 전압", "Напряжения выводов", "Tensions broches", "Tensioni pin"),
    [FM_S_PRESENT]         = L("Present", "已检测", "已偵測", "検出", "감지됨", "Обнаружен", "Présent", "Presente"),
    [FM_S_ABSENT]          = L("Absent", "未检测", "未偵測", "未検出", "없음", "Не обнаружен", "Absent", "Assente"),
    [FM_S_FLASH_SEQ]       = L("Flash sequence", "Flash 序号", "Flash 序號", "フラッシュ番号", "플래시 순번", "Номер Flash", "N° flash", "Sequenza flash"),
    [FM_S_PROTO_VER]       = L("Protocol version", "协议版本", "協議版本", "プロトコル版", "프로토콜 버전", "Версия протокола", "Version protocole", "Versione protocollo"),
    [FM_S_PARAM_COUNT]     = L("Parameter count", "参数数量", "參數數量", "パラメータ数", "파라미터 수", "Кол-во параметров", "Nombre de paramètres", "Numero parametri"),
    [FM_S_DEVICE_RESET]    = L("Device restart", "设备重启", "裝置重啟", "デバイス再起動", "장치 재시작", "Перезапуск устройства", "Redémarrage", "Riavvio"),
    [FM_S_CONFIRM_WRITE]   = L("Write all parameters to flash?", "将所有参数写入 Flash？", "將所有參數寫入 Flash？", "全パラメータをフラッシュに保存しますか？", "모든 파라미터를 플래시에 저장할까요?", "Записать все параметры во Flash?", "Écrire tous les paramètres en flash ?", "Scrivere tutti i parametri in flash?"),
    [FM_S_CONFIRM_RELOAD]  = L("Reload parameters from flash?", "从 Flash 重新加载参数？", "從 Flash 重新載入參數？", "フラッシュから再読み込みしますか？", "플래시에서 다시 불러올까요?", "Перезагрузить параметры из Flash?", "Recharger les paramètres depuis la flash ?", "Ricaricare i parametri dalla flash?"),
    [FM_S_WRITE_BLOCKED_RUNNING]=L("Stop both motors before writing to flash", "写入 Flash 前请先停止两台电机", "寫入 Flash 前請先停止兩台電機", "書き込み前に両モータを停止してください", "플래시 저장 전 두 모터를 정지하세요", "Перед записью остановите двигатели", "Arrêtez les moteurs avant d'écrire", "Ferma i motori prima di scrivere"),
    [FM_S_DONE]            = L("Done", "完成", "完成", "完了", "완료", "Готово", "Terminé", "Fatto"),
};

static fm_lang_t s_lang = FM_LANG_EN;

static const char *const s_lang_name[FM_LANG_COUNT] = {
    "English",
    "简体中文",
    "繁體中文",
    "日本語",
    "한국어",
    "Русский",
    "Français",
    "Italiano",
};

void fm_i18n_set_lang(fm_lang_t lang)
{
    if (lang < 0 || lang >= FM_LANG_COUNT)
        lang = FM_LANG_EN;
    s_lang = lang;
}

fm_lang_t fm_i18n_lang(void)
{
    return s_lang;
}

const char *fm_lang_name(fm_lang_t lang)
{
    if (lang < 0 || lang >= FM_LANG_COUNT)
        lang = FM_LANG_EN;
    return s_lang_name[lang];
}

const char *fm_tr(fm_str_t id)
{
    const char *s;

    if ((int)id < 0 || (int)id >= FM_S_COUNT)
        return "";

    s = s_text[id][s_lang];
    if (s == NULL || s[0] == '\0')
        s = s_text[id][FM_LANG_EN];
    return (s != NULL) ? s : "";
}

const char *fm_state_name(int state)
{
    static const fm_str_t map[FM_ST_COUNT] = {
        FM_S_ST_IDLE, FM_S_ST_ALIGN, FM_S_ST_RUN, FM_S_ST_STOP,
        FM_S_ST_FAULT, FM_S_ST_OLTEST, FM_S_ST_HOLD
    };

    if (state < 0 || state >= FM_ST_COUNT)
        return fm_tr(FM_S_UNKNOWN);
    return fm_tr(map[state]);
}

const char *fm_fault_name(int bits, char *buf, unsigned buflen)
{
    static const struct {
        int bit;
        fm_str_t id;
    } map[] = {
        { FM_FAULT_OC,    FM_S_FAULT_OC },
        { FM_FAULT_OV,    FM_S_FAULT_OV },
        { FM_FAULT_UV,    FM_S_FAULT_UV },
        { FM_FAULT_OT,    FM_S_FAULT_OT },
        { FM_FAULT_HALL,  FM_S_FAULT_HALL },
        { FM_FAULT_ENC,   FM_S_FAULT_ENC },
        { FM_FAULT_HW,    FM_S_FAULT_HW },
        { FM_FAULT_START, FM_S_FAULT_START },
        { FM_FAULT_PARAM, FM_S_FAULT_PARAM },
    };
    unsigned i;
    size_t used = 0;

    if (buf == NULL || buflen == 0)
        return "";
    buf[0] = '\0';
    if (bits == 0)
        return "-";

    for (i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        const char *name;
        size_t len;

        if ((bits & map[i].bit) == 0)
            continue;
        name = fm_tr(map[i].id);
        len = strlen(name);
        if (used + len + 2 >= buflen)
            break;
        if (used)
            buf[used++] = '|';
        memcpy(&buf[used], name, len);
        used += len;
        buf[used] = '\0';
    }

    return buf;
}
