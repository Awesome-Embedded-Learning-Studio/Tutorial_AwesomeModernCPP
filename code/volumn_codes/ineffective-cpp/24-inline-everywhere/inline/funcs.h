#pragma once
// Ineffective C++ 24 - 到处加 inline 的头文件
// 200 个函数全写在头文件里加 inline，每个 include 它的 .cpp 都要编译这 200 个函数体

inline int f0(int x) {
    return x * 3 + 1;
}
inline int f1(int x) {
    return f0(x) + 1;
}
inline int f2(int x) {
    return f1(x) + 2;
}
inline int f3(int x) {
    return f2(x) + 3;
}
inline int f4(int x) {
    return f3(x) + 4;
}
inline int f5(int x) {
    return f4(x) + 5;
}
inline int f6(int x) {
    return f5(x) + 6;
}
inline int f7(int x) {
    return f6(x) + 7;
}
inline int f8(int x) {
    return f7(x) + 8;
}
inline int f9(int x) {
    return f8(x) + 9;
}
inline int f10(int x) {
    return f9(x) + 10;
}
inline int f11(int x) {
    return f10(x) + 11;
}
inline int f12(int x) {
    return f11(x) + 12;
}
inline int f13(int x) {
    return f12(x) + 13;
}
inline int f14(int x) {
    return f13(x) + 14;
}
inline int f15(int x) {
    return f14(x) + 15;
}
inline int f16(int x) {
    return f15(x) + 16;
}
inline int f17(int x) {
    return f16(x) + 17;
}
inline int f18(int x) {
    return f17(x) + 18;
}
inline int f19(int x) {
    return f18(x) + 19;
}
inline int f20(int x) {
    return f19(x) + 20;
}
inline int f21(int x) {
    return f20(x) + 21;
}
inline int f22(int x) {
    return f21(x) + 22;
}
inline int f23(int x) {
    return f22(x) + 23;
}
inline int f24(int x) {
    return f23(x) + 24;
}
inline int f25(int x) {
    return f24(x) + 25;
}
inline int f26(int x) {
    return f25(x) + 26;
}
inline int f27(int x) {
    return f26(x) + 27;
}
inline int f28(int x) {
    return f27(x) + 28;
}
inline int f29(int x) {
    return f28(x) + 29;
}
inline int f30(int x) {
    return f29(x) + 30;
}
inline int f31(int x) {
    return f30(x) + 31;
}
inline int f32(int x) {
    return f31(x) + 32;
}
inline int f33(int x) {
    return f32(x) + 33;
}
inline int f34(int x) {
    return f33(x) + 34;
}
inline int f35(int x) {
    return f34(x) + 35;
}
inline int f36(int x) {
    return f35(x) + 36;
}
inline int f37(int x) {
    return f36(x) + 37;
}
inline int f38(int x) {
    return f37(x) + 38;
}
inline int f39(int x) {
    return f38(x) + 39;
}
inline int f40(int x) {
    return f39(x) + 40;
}
inline int f41(int x) {
    return f40(x) + 41;
}
inline int f42(int x) {
    return f41(x) + 42;
}
inline int f43(int x) {
    return f42(x) + 43;
}
inline int f44(int x) {
    return f43(x) + 44;
}
inline int f45(int x) {
    return f44(x) + 45;
}
inline int f46(int x) {
    return f45(x) + 46;
}
inline int f47(int x) {
    return f46(x) + 47;
}
inline int f48(int x) {
    return f47(x) + 48;
}
inline int f49(int x) {
    return f48(x) + 49;
}
inline int f50(int x) {
    return f49(x) + 50;
}
inline int f51(int x) {
    return f50(x) + 51;
}
inline int f52(int x) {
    return f51(x) + 52;
}
inline int f53(int x) {
    return f52(x) + 53;
}
inline int f54(int x) {
    return f53(x) + 54;
}
inline int f55(int x) {
    return f54(x) + 55;
}
inline int f56(int x) {
    return f55(x) + 56;
}
inline int f57(int x) {
    return f56(x) + 57;
}
inline int f58(int x) {
    return f57(x) + 58;
}
inline int f59(int x) {
    return f58(x) + 59;
}
inline int f60(int x) {
    return f59(x) + 60;
}
inline int f61(int x) {
    return f60(x) + 61;
}
inline int f62(int x) {
    return f61(x) + 62;
}
inline int f63(int x) {
    return f62(x) + 63;
}
inline int f64(int x) {
    return f63(x) + 64;
}
inline int f65(int x) {
    return f64(x) + 65;
}
inline int f66(int x) {
    return f65(x) + 66;
}
inline int f67(int x) {
    return f66(x) + 67;
}
inline int f68(int x) {
    return f67(x) + 68;
}
inline int f69(int x) {
    return f68(x) + 69;
}
inline int f70(int x) {
    return f69(x) + 70;
}
inline int f71(int x) {
    return f70(x) + 71;
}
inline int f72(int x) {
    return f71(x) + 72;
}
inline int f73(int x) {
    return f72(x) + 73;
}
inline int f74(int x) {
    return f73(x) + 74;
}
inline int f75(int x) {
    return f74(x) + 75;
}
inline int f76(int x) {
    return f75(x) + 76;
}
inline int f77(int x) {
    return f76(x) + 77;
}
inline int f78(int x) {
    return f77(x) + 78;
}
inline int f79(int x) {
    return f78(x) + 79;
}
inline int f80(int x) {
    return f79(x) + 80;
}
inline int f81(int x) {
    return f80(x) + 81;
}
inline int f82(int x) {
    return f81(x) + 82;
}
inline int f83(int x) {
    return f82(x) + 83;
}
inline int f84(int x) {
    return f83(x) + 84;
}
inline int f85(int x) {
    return f84(x) + 85;
}
inline int f86(int x) {
    return f85(x) + 86;
}
inline int f87(int x) {
    return f86(x) + 87;
}
inline int f88(int x) {
    return f87(x) + 88;
}
inline int f89(int x) {
    return f88(x) + 89;
}
inline int f90(int x) {
    return f89(x) + 90;
}
inline int f91(int x) {
    return f90(x) + 91;
}
inline int f92(int x) {
    return f91(x) + 92;
}
inline int f93(int x) {
    return f92(x) + 93;
}
inline int f94(int x) {
    return f93(x) + 94;
}
inline int f95(int x) {
    return f94(x) + 95;
}
inline int f96(int x) {
    return f95(x) + 96;
}
inline int f97(int x) {
    return f96(x) + 97;
}
inline int f98(int x) {
    return f97(x) + 98;
}
inline int f99(int x) {
    return f98(x) + 99;
}
inline int f100(int x) {
    return f99(x) + 100;
}
inline int f101(int x) {
    return f100(x) + 101;
}
inline int f102(int x) {
    return f101(x) + 102;
}
inline int f103(int x) {
    return f102(x) + 103;
}
inline int f104(int x) {
    return f103(x) + 104;
}
inline int f105(int x) {
    return f104(x) + 105;
}
inline int f106(int x) {
    return f105(x) + 106;
}
inline int f107(int x) {
    return f106(x) + 107;
}
inline int f108(int x) {
    return f107(x) + 108;
}
inline int f109(int x) {
    return f108(x) + 109;
}
inline int f110(int x) {
    return f109(x) + 110;
}
inline int f111(int x) {
    return f110(x) + 111;
}
inline int f112(int x) {
    return f111(x) + 112;
}
inline int f113(int x) {
    return f112(x) + 113;
}
inline int f114(int x) {
    return f113(x) + 114;
}
inline int f115(int x) {
    return f114(x) + 115;
}
inline int f116(int x) {
    return f115(x) + 116;
}
inline int f117(int x) {
    return f116(x) + 117;
}
inline int f118(int x) {
    return f117(x) + 118;
}
inline int f119(int x) {
    return f118(x) + 119;
}
inline int f120(int x) {
    return f119(x) + 120;
}
inline int f121(int x) {
    return f120(x) + 121;
}
inline int f122(int x) {
    return f121(x) + 122;
}
inline int f123(int x) {
    return f122(x) + 123;
}
inline int f124(int x) {
    return f123(x) + 124;
}
inline int f125(int x) {
    return f124(x) + 125;
}
inline int f126(int x) {
    return f125(x) + 126;
}
inline int f127(int x) {
    return f126(x) + 127;
}
inline int f128(int x) {
    return f127(x) + 128;
}
inline int f129(int x) {
    return f128(x) + 129;
}
inline int f130(int x) {
    return f129(x) + 130;
}
inline int f131(int x) {
    return f130(x) + 131;
}
inline int f132(int x) {
    return f131(x) + 132;
}
inline int f133(int x) {
    return f132(x) + 133;
}
inline int f134(int x) {
    return f133(x) + 134;
}
inline int f135(int x) {
    return f134(x) + 135;
}
inline int f136(int x) {
    return f135(x) + 136;
}
inline int f137(int x) {
    return f136(x) + 137;
}
inline int f138(int x) {
    return f137(x) + 138;
}
inline int f139(int x) {
    return f138(x) + 139;
}
inline int f140(int x) {
    return f139(x) + 140;
}
inline int f141(int x) {
    return f140(x) + 141;
}
inline int f142(int x) {
    return f141(x) + 142;
}
inline int f143(int x) {
    return f142(x) + 143;
}
inline int f144(int x) {
    return f143(x) + 144;
}
inline int f145(int x) {
    return f144(x) + 145;
}
inline int f146(int x) {
    return f145(x) + 146;
}
inline int f147(int x) {
    return f146(x) + 147;
}
inline int f148(int x) {
    return f147(x) + 148;
}
inline int f149(int x) {
    return f148(x) + 149;
}
inline int f150(int x) {
    return f149(x) + 150;
}
inline int f151(int x) {
    return f150(x) + 151;
}
inline int f152(int x) {
    return f151(x) + 152;
}
inline int f153(int x) {
    return f152(x) + 153;
}
inline int f154(int x) {
    return f153(x) + 154;
}
inline int f155(int x) {
    return f154(x) + 155;
}
inline int f156(int x) {
    return f155(x) + 156;
}
inline int f157(int x) {
    return f156(x) + 157;
}
inline int f158(int x) {
    return f157(x) + 158;
}
inline int f159(int x) {
    return f158(x) + 159;
}
inline int f160(int x) {
    return f159(x) + 160;
}
inline int f161(int x) {
    return f160(x) + 161;
}
inline int f162(int x) {
    return f161(x) + 162;
}
inline int f163(int x) {
    return f162(x) + 163;
}
inline int f164(int x) {
    return f163(x) + 164;
}
inline int f165(int x) {
    return f164(x) + 165;
}
inline int f166(int x) {
    return f165(x) + 166;
}
inline int f167(int x) {
    return f166(x) + 167;
}
inline int f168(int x) {
    return f167(x) + 168;
}
inline int f169(int x) {
    return f168(x) + 169;
}
inline int f170(int x) {
    return f169(x) + 170;
}
inline int f171(int x) {
    return f170(x) + 171;
}
inline int f172(int x) {
    return f171(x) + 172;
}
inline int f173(int x) {
    return f172(x) + 173;
}
inline int f174(int x) {
    return f173(x) + 174;
}
inline int f175(int x) {
    return f174(x) + 175;
}
inline int f176(int x) {
    return f175(x) + 176;
}
inline int f177(int x) {
    return f176(x) + 177;
}
inline int f178(int x) {
    return f177(x) + 178;
}
inline int f179(int x) {
    return f178(x) + 179;
}
inline int f180(int x) {
    return f179(x) + 180;
}
inline int f181(int x) {
    return f180(x) + 181;
}
inline int f182(int x) {
    return f181(x) + 182;
}
inline int f183(int x) {
    return f182(x) + 183;
}
inline int f184(int x) {
    return f183(x) + 184;
}
inline int f185(int x) {
    return f184(x) + 185;
}
inline int f186(int x) {
    return f185(x) + 186;
}
inline int f187(int x) {
    return f186(x) + 187;
}
inline int f188(int x) {
    return f187(x) + 188;
}
inline int f189(int x) {
    return f188(x) + 189;
}
inline int f190(int x) {
    return f189(x) + 190;
}
inline int f191(int x) {
    return f190(x) + 191;
}
inline int f192(int x) {
    return f191(x) + 192;
}
inline int f193(int x) {
    return f192(x) + 193;
}
inline int f194(int x) {
    return f193(x) + 194;
}
inline int f195(int x) {
    return f194(x) + 195;
}
inline int f196(int x) {
    return f195(x) + 196;
}
inline int f197(int x) {
    return f196(x) + 197;
}
inline int f198(int x) {
    return f197(x) + 198;
}
inline int f199(int x) {
    return f198(x) + 199;
}
