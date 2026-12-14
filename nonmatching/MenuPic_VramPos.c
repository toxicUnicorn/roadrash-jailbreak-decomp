extern s16 D_80089CCC[];
extern s16 D_80089CD4[];
extern s16 D_80089CDC[];
extern s16 D_80089CE4[];
extern s16 D_80089CEC[];
extern s16 D_80089CF4[];
extern s16 D_80089CFC[];
extern s16 D_80089D04[];
extern s16 D_80089D0C[];
extern s16 D_80089D14[];
extern s16 D_80089D1C[];
extern s16 D_80089D24[];
extern s16 D_80089D2C[];
extern s16 D_80089D34[];
extern s16 D_80089D3C[];
extern s16 D_80089D44[];
extern s16 D_80089D4C[];
extern s16 D_80089D54[];
extern s16 D_80089D5C[];
extern s16 D_80089D64[];
extern s16 D_80089D6C[];
extern s16 D_80089D74[];
extern s16 D_80089D7C[];
extern s16 D_80089D84[];
extern s16 D_80089D8C[];
extern s16 D_80089D94[];
extern s16 D_80089D9C[];
extern s16 D_80089DA4[];
extern s16 D_80089DAC[];
extern s16 D_80089DB4[];
extern s16 D_80089DBC[];
extern s16 D_80089DC4[];
extern s16 D_80089DCC[];
extern s16 D_80089DD4[];

// VRAM coordinates of picture id (s16 entry) from tables D_80089CCC–D_80089DD4; unknown id — NULL
// Координати картинки id у VRAM (запис s16) з таблиць D_80089CCC–D_80089DD4; невідомий id — NULL
s16* MenuPic_VramPos(s32 a, s32 b) {
    s16* r = NULL;

    switch ((u32)a) {
    case 0x4E4E5442:
        r = D_80089CCC;
        break;
    case 0x484E5442:
        r = D_80089CD4;
        break;
    case 0x57414C42:
        r = D_80089CEC;
        break;
    case 0x57415242:
        r = D_80089CF4;
        break;
    case 0x4E544253:
        r = D_80089CDC;
        break;
    case 0x48544253:
        r = D_80089CE4;
        break;
    case 0x57524155:
        r = D_80089CFC;
        break;
    case 0x57524144:
        r = D_80089D04;
        break;
    case 0x5752414C:
        r = D_80089D0C;
        break;
    case 0x57524152:
        r = D_80089D14;
        break;
    case 0x31304744:
    case 0x31304E41:
    case 0x31434142:
    case 0x32304744:
    case 0x32304E41:
    case 0x32434142:
    case 0x33304744:
    case 0x484C5053:
        r = D_80089D24;
        break;
    case 0x4C553242:
    case 0x4C554742:
    case 0x4C55474C:
        r = D_80089D64;
        break;
    case 0x52553144:
    case 0x52553153:
    case 0x52553242:
    case 0x52553244:
    case 0x52553253:
    case 0x52553344:
    case 0x52554742:
    case 0x5255474C:
        r = D_80089D6C;
        break;
    case 0x4B485344:
    case 0x4C4C3242:
    case 0x4C4C4742:
    case 0x4C4C474C:
    case 0x4C544744:
        r = D_80089D74;
        break;
    case 0x524C3144:
    case 0x524C3153:
    case 0x524C3244:
    case 0x524C3253:
    case 0x524C3344:
    case 0x524C4742:
    case 0x524C474C:
        r = D_80089D7C;
        break;
    case 0x524C3242:
        r = D_80089D84;
        break;
    case 0x44414F4C:
    case 0x44455243:
    case 0x444B5257:
    case 0x44545342:
    case 0x454B554A:
    case 0x454D4954:
    case 0x45564153:
    case 0x45564946:
    case 0x4C474E53:
    case 0x4C49414A:
    case 0x4C554B53:
    case 0x4E49414D:
    case 0x4E54504F:
    case 0x504C564C:
    case 0x52414353:
    case 0x524C5443:
    case 0x524E4E57:
    case 0x52534F4C:
    case 0x53494F4E:
    case 0x53504152:
    case 0x53504F43:
    case 0x544C5352:
    case 0x544C554D:
    case 0x59505254:
        r = D_80089D1C;
        break;
    case 0x45525153:
        r = D_80089D34;
        break;
    case 0x47495254:
        r = D_80089D3C;
        break;
    case 0x4C435243:
        r = D_80089D44;
        break;
    case 0x585F504A:
        r = D_80089D4C;
        break;
    case 0x4455504A:
        r = D_80089D54;
        break;
    case 0x524C504A:
        r = D_80089D5C;
        break;
    case 0x4B48434E:
        r = D_80089D8C;
        break;
    case 0x42554C43:
        r = D_80089D94;
        break;
    case 0x444F4F57:
        r = D_80089D9C;
        break;
    case 0x52414243:
        r = D_80089DA4;
        break;
    case 0x4E414843:
        r = D_80089DAC;
        break;
    case 0x45504950:
        r = D_80089DB4;
        break;
    case 0x444F5250:
        r = D_80089DBC;
        break;
    case 0x4E555453:
        r = D_80089DC4;
        break;
    case 0x59525053:
        r = D_80089DCC;
        break;
    case 0x4F4C4148:
        r = D_80089DD4;
        break;
    case 0x31305345:
    case 0x32305345:
    case 0x33305345:
    case 0x34305345:
    case 0x35305345:
    case 0x36305345:
        r = D_80089D2C;
        break;
    case 0x30315346:
    case 0x30315353:
    case 0x30315542:
    case 0x30325346:
    case 0x30335346:
    case 0x30345346:
    case 0x30345353:
    case 0x30355346:
    case 0x30355353:
    case 0x30365346:
    case 0x3130424A:
    case 0x31304C4A:
    case 0x31304E57:
    case 0x31304F4C:
    case 0x31305053:
    case 0x31305250:
    case 0x31305257:
    case 0x31305346:
    case 0x31305353:
    case 0x31305450:
    case 0x31305542:
    case 0x31315346:
    case 0x31315353:
    case 0x31315542:
    case 0x31325346:
    case 0x31345346:
    case 0x31345353:
    case 0x31355346:
    case 0x31355353:
    case 0x31365346:
    case 0x31415053:
    case 0x31415243:
    case 0x31425053:
    case 0x31425243:
    case 0x3146414B:
    case 0x31504344:
    case 0x3150434B:
    case 0x31504F43:
    case 0x31524744:
    case 0x3152474B:
    case 0x31534544:
    case 0x31535053:
    case 0x31535243:
    case 0x31544C44:
    case 0x31544C4B:
    case 0x3230424A:
    case 0x32304C4A:
    case 0x32304E57:
    case 0x32304F4C:
    case 0x32305053:
    case 0x32305250:
    case 0x32305257:
    case 0x32305346:
    case 0x32305353:
    case 0x32305450:
    case 0x32305542:
    case 0x32315346:
    case 0x32315353:
    case 0x32325346:
    case 0x32345346:
    case 0x32345353:
    case 0x32355346:
    case 0x32355353:
    case 0x32365346:
    case 0x32415053:
    case 0x32415243:
    case 0x32425053:
    case 0x32425243:
    case 0x3246414B:
    case 0x32504344:
    case 0x3250434B:
    case 0x32504F43:
    case 0x32524744:
    case 0x3252474B:
    case 0x32534544:
    case 0x32535053:
    case 0x32535243:
    case 0x32544C44:
    case 0x32544C4B:
    case 0x3330424A:
    case 0x33304C4A:
    case 0x33304E57:
    case 0x33304F4C:
    case 0x33305250:
    case 0x33305257:
    case 0x33305346:
    case 0x33305353:
    case 0x33305542:
    case 0x33315346:
    case 0x33315353:
    case 0x33325346:
    case 0x33345346:
    case 0x33345353:
    case 0x33355346:
    case 0x33355353:
    case 0x33365346:
    case 0x33415053:
    case 0x33415243:
    case 0x33425053:
    case 0x33425243:
    case 0x3346414B:
    case 0x33504F43:
    case 0x33534544:
    case 0x33535053:
    case 0x33535243:
    case 0x3430424A:
    case 0x34304C4A:
    case 0x34304E57:
    case 0x34304F4C:
    case 0x34305250:
    case 0x34305257:
    case 0x34305346:
    case 0x34305353:
    case 0x34305542:
    case 0x34315346:
    case 0x34315353:
    case 0x34325346:
    case 0x34345346:
    case 0x34345353:
    case 0x34355346:
    case 0x34355353:
    case 0x34365346:
    case 0x3530424A:
    case 0x35304C4A:
    case 0x35304E57:
    case 0x35304F4C:
    case 0x35305250:
    case 0x35305257:
    case 0x35305346:
    case 0x35305353:
    case 0x35305542:
    case 0x35315346:
    case 0x35315353:
    case 0x35325346:
    case 0x35345346:
    case 0x35345353:
    case 0x35355346:
    case 0x35355353:
    case 0x3630424A:
    case 0x36304C4A:
    case 0x36305250:
    case 0x36305346:
    case 0x36305353:
    case 0x36305542:
    case 0x36315346:
    case 0x36315353:
    case 0x36325346:
    case 0x36345346:
    case 0x36345353:
    case 0x36355346:
    case 0x3730424A:
    case 0x37305346:
    case 0x37305353:
    case 0x37305542:
    case 0x37315346:
    case 0x37315353:
    case 0x37325346:
    case 0x37345346:
    case 0x37345353:
    case 0x37355346:
    case 0x3830424A:
    case 0x38305346:
    case 0x38305353:
    case 0x38305542:
    case 0x38315346:
    case 0x38315353:
    case 0x38325346:
    case 0x38335346:
    case 0x38335353:
    case 0x38345346:
    case 0x38345353:
    case 0x38355346:
    case 0x39305346:
    case 0x39305353:
    case 0x39305542:
    case 0x39315346:
    case 0x39325346:
    case 0x39335346:
    case 0x39335353:
    case 0x39345346:
    case 0x39345353:
    case 0x39355346:
    case 0x414B4C4A:
    case 0x44474E47:
    case 0x474C424A:
    case 0x474C4353:
    case 0x474C4848:
    case 0x474C4853:
    case 0x474C4E43:
    case 0x474C4F35:
    case 0x474C5243:
    case 0x474C5252:
    case 0x474C5454:
    case 0x474C5954:
    case 0x4B474E47:
    case 0x504C424A:
    case 0x504C5444:
    case 0x504C5447:
    case 0x53444C4A:
        r = D_80089D2C;
        break;
    }
    return r;
}
