// 9/33 mismatched (2 structural): the original loads 1 for 0x30/0x60/0x6 into a0 early (after li 4), but leaves the
// numPlayers write itself after unk38. Here numPlayers = 1 right after course gives an early li a0, but the write also
// goes early. In the source order (22/33) GCC hoists these stores with li v1,1 above the zero writes. A shared variable
// n = 1 also folds unk3; permuter (5 min) gave only new_var hacks (best 120).
// Trying 5832 orders of the three writes of 1 and chains a = b = 1 (2026-10-30) gave nothing better than this.
// 9/33 розбіжних (2 структурні): оригінал завантажує 1 для 0x30/0x60/0x6 в a0 рано (після li 4), а сам запис numPlayers
// лишає після unk38. Тут numPlayers = 1 одразу після course дає ранній li a0, але й запис іде рано. У вихідному порядку
// (22/33) GCC піднімає ці збереження з li v1,1 над записами нулів. Спільна змінна n = 1 згортає й unk3; permuter (5 хв)
// дав лише new_var-хаки (найкраще 120).
// Перебір 5832 порядків трьох записів 1 і ланцюжків a = b = 1 (2026-10-30) кращого за цей не дав.
extern GameState gGameStateData;

void GameState_Init(void) {
    gGameState = &gGameStateData;
    gGameState->unk3 = 1;
    gGameState->raceMode = 0x22;
    gGameState->course = 4;
    gGameState->numPlayers = 1;
    gGameState->unk48[1] = 9;
    gGameState->raceFlags = 3;
    gGameState->arrestQuota = 3;
    gGameState->unkC = 0;
    gGameState->unk28 = 0;
    gGameState->unk2A = 0;
    gGameState->unk2C = 0;
    gGameState->rankTier = 0;
    gGameState->difficulty = 0;
    gGameState->qualified = 0;
    gGameState->unk38 = 0;
    gGameState->unk48[0] = 0;
    gGameState->unk58 = 0;
    gGameState->unk5C = 0;
    gGameState->unk60 = 1;
    gGameState->rival = 1;
    gGameState->unk8 = 0x78;
}
