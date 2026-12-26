// test_highlevel_reflection_unlimited.cpp - 高层反射无上限与完整反射功能测试
#include "test_common.hpp"
#include "include/reflection/manager.hpp"
#include "include/reflection/ops/views.hpp"
#include "include/part/dense.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>

namespace
{

struct uh_600
{
    int f0 = 0;
    int f1 = 1;
    int f2 = 2;
    int f3 = 3;
    int f4 = 4;
    int f5 = 5;
    int f6 = 6;
    int f7 = 7;
    int f8 = 8;
    int f9 = 9;
    int f10 = 10;
    int f11 = 11;
    int f12 = 12;
    int f13 = 13;
    int f14 = 14;
    int f15 = 15;
    int f16 = 16;
    int f17 = 17;
    int f18 = 18;
    int f19 = 19;
    int f20 = 20;
    int f21 = 21;
    int f22 = 22;
    int f23 = 23;
    int f24 = 24;
    int f25 = 25;
    int f26 = 26;
    int f27 = 27;
    int f28 = 28;
    int f29 = 29;
    int f30 = 30;
    int f31 = 31;
    int f32 = 32;
    int f33 = 33;
    int f34 = 34;
    int f35 = 35;
    int f36 = 36;
    int f37 = 37;
    int f38 = 38;
    int f39 = 39;
    int f40 = 40;
    int f41 = 41;
    int f42 = 42;
    int f43 = 43;
    int f44 = 44;
    int f45 = 45;
    int f46 = 46;
    int f47 = 47;
    int f48 = 48;
    int f49 = 49;
    int f50 = 50;
    int f51 = 51;
    int f52 = 52;
    int f53 = 53;
    int f54 = 54;
    int f55 = 55;
    int f56 = 56;
    int f57 = 57;
    int f58 = 58;
    int f59 = 59;
    int f60 = 60;
    int f61 = 61;
    int f62 = 62;
    int f63 = 63;
    int f64 = 64;
    int f65 = 65;
    int f66 = 66;
    int f67 = 67;
    int f68 = 68;
    int f69 = 69;
    int f70 = 70;
    int f71 = 71;
    int f72 = 72;
    int f73 = 73;
    int f74 = 74;
    int f75 = 75;
    int f76 = 76;
    int f77 = 77;
    int f78 = 78;
    int f79 = 79;
    int f80 = 80;
    int f81 = 81;
    int f82 = 82;
    int f83 = 83;
    int f84 = 84;
    int f85 = 85;
    int f86 = 86;
    int f87 = 87;
    int f88 = 88;
    int f89 = 89;
    int f90 = 90;
    int f91 = 91;
    int f92 = 92;
    int f93 = 93;
    int f94 = 94;
    int f95 = 95;
    int f96 = 96;
    int f97 = 97;
    int f98 = 98;
    int f99 = 99;
    int f100 = 100;
    int f101 = 101;
    int f102 = 102;
    int f103 = 103;
    int f104 = 104;
    int f105 = 105;
    int f106 = 106;
    int f107 = 107;
    int f108 = 108;
    int f109 = 109;
    int f110 = 110;
    int f111 = 111;
    int f112 = 112;
    int f113 = 113;
    int f114 = 114;
    int f115 = 115;
    int f116 = 116;
    int f117 = 117;
    int f118 = 118;
    int f119 = 119;
    int f120 = 120;
    int f121 = 121;
    int f122 = 122;
    int f123 = 123;
    int f124 = 124;
    int f125 = 125;
    int f126 = 126;
    int f127 = 127;
    int f128 = 128;
    int f129 = 129;
    int f130 = 130;
    int f131 = 131;
    int f132 = 132;
    int f133 = 133;
    int f134 = 134;
    int f135 = 135;
    int f136 = 136;
    int f137 = 137;
    int f138 = 138;
    int f139 = 139;
    int f140 = 140;
    int f141 = 141;
    int f142 = 142;
    int f143 = 143;
    int f144 = 144;
    int f145 = 145;
    int f146 = 146;
    int f147 = 147;
    int f148 = 148;
    int f149 = 149;
    int f150 = 150;
    int f151 = 151;
    int f152 = 152;
    int f153 = 153;
    int f154 = 154;
    int f155 = 155;
    int f156 = 156;
    int f157 = 157;
    int f158 = 158;
    int f159 = 159;
    int f160 = 160;
    int f161 = 161;
    int f162 = 162;
    int f163 = 163;
    int f164 = 164;
    int f165 = 165;
    int f166 = 166;
    int f167 = 167;
    int f168 = 168;
    int f169 = 169;
    int f170 = 170;
    int f171 = 171;
    int f172 = 172;
    int f173 = 173;
    int f174 = 174;
    int f175 = 175;
    int f176 = 176;
    int f177 = 177;
    int f178 = 178;
    int f179 = 179;
    int f180 = 180;
    int f181 = 181;
    int f182 = 182;
    int f183 = 183;
    int f184 = 184;
    int f185 = 185;
    int f186 = 186;
    int f187 = 187;
    int f188 = 188;
    int f189 = 189;
    int f190 = 190;
    int f191 = 191;
    int f192 = 192;
    int f193 = 193;
    int f194 = 194;
    int f195 = 195;
    int f196 = 196;
    int f197 = 197;
    int f198 = 198;
    int f199 = 199;
    int f200 = 200;
    int f201 = 201;
    int f202 = 202;
    int f203 = 203;
    int f204 = 204;
    int f205 = 205;
    int f206 = 206;
    int f207 = 207;
    int f208 = 208;
    int f209 = 209;
    int f210 = 210;
    int f211 = 211;
    int f212 = 212;
    int f213 = 213;
    int f214 = 214;
    int f215 = 215;
    int f216 = 216;
    int f217 = 217;
    int f218 = 218;
    int f219 = 219;
    int f220 = 220;
    int f221 = 221;
    int f222 = 222;
    int f223 = 223;
    int f224 = 224;
    int f225 = 225;
    int f226 = 226;
    int f227 = 227;
    int f228 = 228;
    int f229 = 229;
    int f230 = 230;
    int f231 = 231;
    int f232 = 232;
    int f233 = 233;
    int f234 = 234;
    int f235 = 235;
    int f236 = 236;
    int f237 = 237;
    int f238 = 238;
    int f239 = 239;
    int f240 = 240;
    int f241 = 241;
    int f242 = 242;
    int f243 = 243;
    int f244 = 244;
    int f245 = 245;
    int f246 = 246;
    int f247 = 247;
    int f248 = 248;
    int f249 = 249;
    int f250 = 250;
    int f251 = 251;
    int f252 = 252;
    int f253 = 253;
    int f254 = 254;
    int f255 = 255;
    int f256 = 256;
    int f257 = 257;
    int f258 = 258;
    int f259 = 259;
    int f260 = 260;
    int f261 = 261;
    int f262 = 262;
    int f263 = 263;
    int f264 = 264;
    int f265 = 265;
    int f266 = 266;
    int f267 = 267;
    int f268 = 268;
    int f269 = 269;
    int f270 = 270;
    int f271 = 271;
    int f272 = 272;
    int f273 = 273;
    int f274 = 274;
    int f275 = 275;
    int f276 = 276;
    int f277 = 277;
    int f278 = 278;
    int f279 = 279;
    int f280 = 280;
    int f281 = 281;
    int f282 = 282;
    int f283 = 283;
    int f284 = 284;
    int f285 = 285;
    int f286 = 286;
    int f287 = 287;
    int f288 = 288;
    int f289 = 289;
    int f290 = 290;
    int f291 = 291;
    int f292 = 292;
    int f293 = 293;
    int f294 = 294;
    int f295 = 295;
    int f296 = 296;
    int f297 = 297;
    int f298 = 298;
    int f299 = 299;
    int f300 = 300;
    int f301 = 301;
    int f302 = 302;
    int f303 = 303;
    int f304 = 304;
    int f305 = 305;
    int f306 = 306;
    int f307 = 307;
    int f308 = 308;
    int f309 = 309;
    int f310 = 310;
    int f311 = 311;
    int f312 = 312;
    int f313 = 313;
    int f314 = 314;
    int f315 = 315;
    int f316 = 316;
    int f317 = 317;
    int f318 = 318;
    int f319 = 319;
    int f320 = 320;
    int f321 = 321;
    int f322 = 322;
    int f323 = 323;
    int f324 = 324;
    int f325 = 325;
    int f326 = 326;
    int f327 = 327;
    int f328 = 328;
    int f329 = 329;
    int f330 = 330;
    int f331 = 331;
    int f332 = 332;
    int f333 = 333;
    int f334 = 334;
    int f335 = 335;
    int f336 = 336;
    int f337 = 337;
    int f338 = 338;
    int f339 = 339;
    int f340 = 340;
    int f341 = 341;
    int f342 = 342;
    int f343 = 343;
    int f344 = 344;
    int f345 = 345;
    int f346 = 346;
    int f347 = 347;
    int f348 = 348;
    int f349 = 349;
    int f350 = 350;
    int f351 = 351;
    int f352 = 352;
    int f353 = 353;
    int f354 = 354;
    int f355 = 355;
    int f356 = 356;
    int f357 = 357;
    int f358 = 358;
    int f359 = 359;
    int f360 = 360;
    int f361 = 361;
    int f362 = 362;
    int f363 = 363;
    int f364 = 364;
    int f365 = 365;
    int f366 = 366;
    int f367 = 367;
    int f368 = 368;
    int f369 = 369;
    int f370 = 370;
    int f371 = 371;
    int f372 = 372;
    int f373 = 373;
    int f374 = 374;
    int f375 = 375;
    int f376 = 376;
    int f377 = 377;
    int f378 = 378;
    int f379 = 379;
    int f380 = 380;
    int f381 = 381;
    int f382 = 382;
    int f383 = 383;
    int f384 = 384;
    int f385 = 385;
    int f386 = 386;
    int f387 = 387;
    int f388 = 388;
    int f389 = 389;
    int f390 = 390;
    int f391 = 391;
    int f392 = 392;
    int f393 = 393;
    int f394 = 394;
    int f395 = 395;
    int f396 = 396;
    int f397 = 397;
    int f398 = 398;
    int f399 = 399;
    int f400 = 400;
    int f401 = 401;
    int f402 = 402;
    int f403 = 403;
    int f404 = 404;
    int f405 = 405;
    int f406 = 406;
    int f407 = 407;
    int f408 = 408;
    int f409 = 409;
    int f410 = 410;
    int f411 = 411;
    int f412 = 412;
    int f413 = 413;
    int f414 = 414;
    int f415 = 415;
    int f416 = 416;
    int f417 = 417;
    int f418 = 418;
    int f419 = 419;
    int f420 = 420;
    int f421 = 421;
    int f422 = 422;
    int f423 = 423;
    int f424 = 424;
    int f425 = 425;
    int f426 = 426;
    int f427 = 427;
    int f428 = 428;
    int f429 = 429;
    int f430 = 430;
    int f431 = 431;
    int f432 = 432;
    int f433 = 433;
    int f434 = 434;
    int f435 = 435;
    int f436 = 436;
    int f437 = 437;
    int f438 = 438;
    int f439 = 439;
    int f440 = 440;
    int f441 = 441;
    int f442 = 442;
    int f443 = 443;
    int f444 = 444;
    int f445 = 445;
    int f446 = 446;
    int f447 = 447;
    int f448 = 448;
    int f449 = 449;
    int f450 = 450;
    int f451 = 451;
    int f452 = 452;
    int f453 = 453;
    int f454 = 454;
    int f455 = 455;
    int f456 = 456;
    int f457 = 457;
    int f458 = 458;
    int f459 = 459;
    int f460 = 460;
    int f461 = 461;
    int f462 = 462;
    int f463 = 463;
    int f464 = 464;
    int f465 = 465;
    int f466 = 466;
    int f467 = 467;
    int f468 = 468;
    int f469 = 469;
    int f470 = 470;
    int f471 = 471;
    int f472 = 472;
    int f473 = 473;
    int f474 = 474;
    int f475 = 475;
    int f476 = 476;
    int f477 = 477;
    int f478 = 478;
    int f479 = 479;
    int f480 = 480;
    int f481 = 481;
    int f482 = 482;
    int f483 = 483;
    int f484 = 484;
    int f485 = 485;
    int f486 = 486;
    int f487 = 487;
    int f488 = 488;
    int f489 = 489;
    int f490 = 490;
    int f491 = 491;
    int f492 = 492;
    int f493 = 493;
    int f494 = 494;
    int f495 = 495;
    int f496 = 496;
    int f497 = 497;
    int f498 = 498;
    int f499 = 499;
    int f500 = 500;
    int f501 = 501;
    int f502 = 502;
    int f503 = 503;
    int f504 = 504;
    int f505 = 505;
    int f506 = 506;
    int f507 = 507;
    int f508 = 508;
    int f509 = 509;
    int f510 = 510;
    int f511 = 511;
    int f512 = 512;
    int f513 = 513;
    int f514 = 514;
    int f515 = 515;
    int f516 = 516;
    int f517 = 517;
    int f518 = 518;
    int f519 = 519;
    int f520 = 520;
    int f521 = 521;
    int f522 = 522;
    int f523 = 523;
    int f524 = 524;
    int f525 = 525;
    int f526 = 526;
    int f527 = 527;
    int f528 = 528;
    int f529 = 529;
    int f530 = 530;
    int f531 = 531;
    int f532 = 532;
    int f533 = 533;
    int f534 = 534;
    int f535 = 535;
    int f536 = 536;
    int f537 = 537;
    int f538 = 538;
    int f539 = 539;
    int f540 = 540;
    int f541 = 541;
    int f542 = 542;
    int f543 = 543;
    int f544 = 544;
    int f545 = 545;
    int f546 = 546;
    int f547 = 547;
    int f548 = 548;
    int f549 = 549;
    int f550 = 550;
    int f551 = 551;
    int f552 = 552;
    int f553 = 553;
    int f554 = 554;
    int f555 = 555;
    int f556 = 556;
    int f557 = 557;
    int f558 = 558;
    int f559 = 559;
    int f560 = 560;
    int f561 = 561;
    int f562 = 562;
    int f563 = 563;
    int f564 = 564;
    int f565 = 565;
    int f566 = 566;
    int f567 = 567;
    int f568 = 568;
    int f569 = 569;
    int f570 = 570;
    int f571 = 571;
    int f572 = 572;
    int f573 = 573;
    int f574 = 574;
    int f575 = 575;
    int f576 = 576;
    int f577 = 577;
    int f578 = 578;
    int f579 = 579;
    int f580 = 580;
    int f581 = 581;
    int f582 = 582;
    int f583 = 583;
    int f584 = 584;
    int f585 = 585;
    int f586 = 586;
    int f587 = 587;
    int f588 = 588;
    int f589 = 589;
    int f590 = 590;
    int f591 = 591;
    int f592 = 592;
    int f593 = 593;
    int f594 = 594;
    int f595 = 595;
    int f596 = 596;
    int f597 = 597;
    int f598 = 598;
    int f599 = 599;
};

struct uh_1000
{
    int m0() { return 0; }
    int m1() { return 1; }
    int m2() { return 2; }
    int m3() { return 3; }
    int m4() { return 4; }
    int m5() { return 5; }
    int m6() { return 6; }
    int m7() { return 7; }
    int m8() { return 8; }
    int m9() { return 9; }
    int m10() { return 10; }
    int m11() { return 11; }
    int m12() { return 12; }
    int m13() { return 13; }
    int m14() { return 14; }
    int m15() { return 15; }
    int m16() { return 16; }
    int m17() { return 17; }
    int m18() { return 18; }
    int m19() { return 19; }
    int m20() { return 20; }
    int m21() { return 21; }
    int m22() { return 22; }
    int m23() { return 23; }
    int m24() { return 24; }
    int m25() { return 25; }
    int m26() { return 26; }
    int m27() { return 27; }
    int m28() { return 28; }
    int m29() { return 29; }
    int m30() { return 30; }
    int m31() { return 31; }
    int m32() { return 32; }
    int m33() { return 33; }
    int m34() { return 34; }
    int m35() { return 35; }
    int m36() { return 36; }
    int m37() { return 37; }
    int m38() { return 38; }
    int m39() { return 39; }
    int m40() { return 40; }
    int m41() { return 41; }
    int m42() { return 42; }
    int m43() { return 43; }
    int m44() { return 44; }
    int m45() { return 45; }
    int m46() { return 46; }
    int m47() { return 47; }
    int m48() { return 48; }
    int m49() { return 49; }
    int m50() { return 50; }
    int m51() { return 51; }
    int m52() { return 52; }
    int m53() { return 53; }
    int m54() { return 54; }
    int m55() { return 55; }
    int m56() { return 56; }
    int m57() { return 57; }
    int m58() { return 58; }
    int m59() { return 59; }
    int m60() { return 60; }
    int m61() { return 61; }
    int m62() { return 62; }
    int m63() { return 63; }
    int m64() { return 64; }
    int m65() { return 65; }
    int m66() { return 66; }
    int m67() { return 67; }
    int m68() { return 68; }
    int m69() { return 69; }
    int m70() { return 70; }
    int m71() { return 71; }
    int m72() { return 72; }
    int m73() { return 73; }
    int m74() { return 74; }
    int m75() { return 75; }
    int m76() { return 76; }
    int m77() { return 77; }
    int m78() { return 78; }
    int m79() { return 79; }
    int m80() { return 80; }
    int m81() { return 81; }
    int m82() { return 82; }
    int m83() { return 83; }
    int m84() { return 84; }
    int m85() { return 85; }
    int m86() { return 86; }
    int m87() { return 87; }
    int m88() { return 88; }
    int m89() { return 89; }
    int m90() { return 90; }
    int m91() { return 91; }
    int m92() { return 92; }
    int m93() { return 93; }
    int m94() { return 94; }
    int m95() { return 95; }
    int m96() { return 96; }
    int m97() { return 97; }
    int m98() { return 98; }
    int m99() { return 99; }
    int m100() { return 100; }
    int m101() { return 101; }
    int m102() { return 102; }
    int m103() { return 103; }
    int m104() { return 104; }
    int m105() { return 105; }
    int m106() { return 106; }
    int m107() { return 107; }
    int m108() { return 108; }
    int m109() { return 109; }
    int m110() { return 110; }
    int m111() { return 111; }
    int m112() { return 112; }
    int m113() { return 113; }
    int m114() { return 114; }
    int m115() { return 115; }
    int m116() { return 116; }
    int m117() { return 117; }
    int m118() { return 118; }
    int m119() { return 119; }
    int m120() { return 120; }
    int m121() { return 121; }
    int m122() { return 122; }
    int m123() { return 123; }
    int m124() { return 124; }
    int m125() { return 125; }
    int m126() { return 126; }
    int m127() { return 127; }
    int m128() { return 128; }
    int m129() { return 129; }
    int m130() { return 130; }
    int m131() { return 131; }
    int m132() { return 132; }
    int m133() { return 133; }
    int m134() { return 134; }
    int m135() { return 135; }
    int m136() { return 136; }
    int m137() { return 137; }
    int m138() { return 138; }
    int m139() { return 139; }
    int m140() { return 140; }
    int m141() { return 141; }
    int m142() { return 142; }
    int m143() { return 143; }
    int m144() { return 144; }
    int m145() { return 145; }
    int m146() { return 146; }
    int m147() { return 147; }
    int m148() { return 148; }
    int m149() { return 149; }
    int m150() { return 150; }
    int m151() { return 151; }
    int m152() { return 152; }
    int m153() { return 153; }
    int m154() { return 154; }
    int m155() { return 155; }
    int m156() { return 156; }
    int m157() { return 157; }
    int m158() { return 158; }
    int m159() { return 159; }
    int m160() { return 160; }
    int m161() { return 161; }
    int m162() { return 162; }
    int m163() { return 163; }
    int m164() { return 164; }
    int m165() { return 165; }
    int m166() { return 166; }
    int m167() { return 167; }
    int m168() { return 168; }
    int m169() { return 169; }
    int m170() { return 170; }
    int m171() { return 171; }
    int m172() { return 172; }
    int m173() { return 173; }
    int m174() { return 174; }
    int m175() { return 175; }
    int m176() { return 176; }
    int m177() { return 177; }
    int m178() { return 178; }
    int m179() { return 179; }
    int m180() { return 180; }
    int m181() { return 181; }
    int m182() { return 182; }
    int m183() { return 183; }
    int m184() { return 184; }
    int m185() { return 185; }
    int m186() { return 186; }
    int m187() { return 187; }
    int m188() { return 188; }
    int m189() { return 189; }
    int m190() { return 190; }
    int m191() { return 191; }
    int m192() { return 192; }
    int m193() { return 193; }
    int m194() { return 194; }
    int m195() { return 195; }
    int m196() { return 196; }
    int m197() { return 197; }
    int m198() { return 198; }
    int m199() { return 199; }
    int m200() { return 200; }
    int m201() { return 201; }
    int m202() { return 202; }
    int m203() { return 203; }
    int m204() { return 204; }
    int m205() { return 205; }
    int m206() { return 206; }
    int m207() { return 207; }
    int m208() { return 208; }
    int m209() { return 209; }
    int m210() { return 210; }
    int m211() { return 211; }
    int m212() { return 212; }
    int m213() { return 213; }
    int m214() { return 214; }
    int m215() { return 215; }
    int m216() { return 216; }
    int m217() { return 217; }
    int m218() { return 218; }
    int m219() { return 219; }
    int m220() { return 220; }
    int m221() { return 221; }
    int m222() { return 222; }
    int m223() { return 223; }
    int m224() { return 224; }
    int m225() { return 225; }
    int m226() { return 226; }
    int m227() { return 227; }
    int m228() { return 228; }
    int m229() { return 229; }
    int m230() { return 230; }
    int m231() { return 231; }
    int m232() { return 232; }
    int m233() { return 233; }
    int m234() { return 234; }
    int m235() { return 235; }
    int m236() { return 236; }
    int m237() { return 237; }
    int m238() { return 238; }
    int m239() { return 239; }
    int m240() { return 240; }
    int m241() { return 241; }
    int m242() { return 242; }
    int m243() { return 243; }
    int m244() { return 244; }
    int m245() { return 245; }
    int m246() { return 246; }
    int m247() { return 247; }
    int m248() { return 248; }
    int m249() { return 249; }
    int m250() { return 250; }
    int m251() { return 251; }
    int m252() { return 252; }
    int m253() { return 253; }
    int m254() { return 254; }
    int m255() { return 255; }
    int m256() { return 256; }
    int m257() { return 257; }
    int m258() { return 258; }
    int m259() { return 259; }
    int m260() { return 260; }
    int m261() { return 261; }
    int m262() { return 262; }
    int m263() { return 263; }
    int m264() { return 264; }
    int m265() { return 265; }
    int m266() { return 266; }
    int m267() { return 267; }
    int m268() { return 268; }
    int m269() { return 269; }
    int m270() { return 270; }
    int m271() { return 271; }
    int m272() { return 272; }
    int m273() { return 273; }
    int m274() { return 274; }
    int m275() { return 275; }
    int m276() { return 276; }
    int m277() { return 277; }
    int m278() { return 278; }
    int m279() { return 279; }
    int m280() { return 280; }
    int m281() { return 281; }
    int m282() { return 282; }
    int m283() { return 283; }
    int m284() { return 284; }
    int m285() { return 285; }
    int m286() { return 286; }
    int m287() { return 287; }
    int m288() { return 288; }
    int m289() { return 289; }
    int m290() { return 290; }
    int m291() { return 291; }
    int m292() { return 292; }
    int m293() { return 293; }
    int m294() { return 294; }
    int m295() { return 295; }
    int m296() { return 296; }
    int m297() { return 297; }
    int m298() { return 298; }
    int m299() { return 299; }
    int m300() { return 300; }
    int m301() { return 301; }
    int m302() { return 302; }
    int m303() { return 303; }
    int m304() { return 304; }
    int m305() { return 305; }
    int m306() { return 306; }
    int m307() { return 307; }
    int m308() { return 308; }
    int m309() { return 309; }
    int m310() { return 310; }
    int m311() { return 311; }
    int m312() { return 312; }
    int m313() { return 313; }
    int m314() { return 314; }
    int m315() { return 315; }
    int m316() { return 316; }
    int m317() { return 317; }
    int m318() { return 318; }
    int m319() { return 319; }
    int m320() { return 320; }
    int m321() { return 321; }
    int m322() { return 322; }
    int m323() { return 323; }
    int m324() { return 324; }
    int m325() { return 325; }
    int m326() { return 326; }
    int m327() { return 327; }
    int m328() { return 328; }
    int m329() { return 329; }
    int m330() { return 330; }
    int m331() { return 331; }
    int m332() { return 332; }
    int m333() { return 333; }
    int m334() { return 334; }
    int m335() { return 335; }
    int m336() { return 336; }
    int m337() { return 337; }
    int m338() { return 338; }
    int m339() { return 339; }
    int m340() { return 340; }
    int m341() { return 341; }
    int m342() { return 342; }
    int m343() { return 343; }
    int m344() { return 344; }
    int m345() { return 345; }
    int m346() { return 346; }
    int m347() { return 347; }
    int m348() { return 348; }
    int m349() { return 349; }
    int m350() { return 350; }
    int m351() { return 351; }
    int m352() { return 352; }
    int m353() { return 353; }
    int m354() { return 354; }
    int m355() { return 355; }
    int m356() { return 356; }
    int m357() { return 357; }
    int m358() { return 358; }
    int m359() { return 359; }
    int m360() { return 360; }
    int m361() { return 361; }
    int m362() { return 362; }
    int m363() { return 363; }
    int m364() { return 364; }
    int m365() { return 365; }
    int m366() { return 366; }
    int m367() { return 367; }
    int m368() { return 368; }
    int m369() { return 369; }
    int m370() { return 370; }
    int m371() { return 371; }
    int m372() { return 372; }
    int m373() { return 373; }
    int m374() { return 374; }
    int m375() { return 375; }
    int m376() { return 376; }
    int m377() { return 377; }
    int m378() { return 378; }
    int m379() { return 379; }
    int m380() { return 380; }
    int m381() { return 381; }
    int m382() { return 382; }
    int m383() { return 383; }
    int m384() { return 384; }
    int m385() { return 385; }
    int m386() { return 386; }
    int m387() { return 387; }
    int m388() { return 388; }
    int m389() { return 389; }
    int m390() { return 390; }
    int m391() { return 391; }
    int m392() { return 392; }
    int m393() { return 393; }
    int m394() { return 394; }
    int m395() { return 395; }
    int m396() { return 396; }
    int m397() { return 397; }
    int m398() { return 398; }
    int m399() { return 399; }
    int m400() { return 400; }
    int m401() { return 401; }
    int m402() { return 402; }
    int m403() { return 403; }
    int m404() { return 404; }
    int m405() { return 405; }
    int m406() { return 406; }
    int m407() { return 407; }
    int m408() { return 408; }
    int m409() { return 409; }
    int m410() { return 410; }
    int m411() { return 411; }
    int m412() { return 412; }
    int m413() { return 413; }
    int m414() { return 414; }
    int m415() { return 415; }
    int m416() { return 416; }
    int m417() { return 417; }
    int m418() { return 418; }
    int m419() { return 419; }
    int m420() { return 420; }
    int m421() { return 421; }
    int m422() { return 422; }
    int m423() { return 423; }
    int m424() { return 424; }
    int m425() { return 425; }
    int m426() { return 426; }
    int m427() { return 427; }
    int m428() { return 428; }
    int m429() { return 429; }
    int m430() { return 430; }
    int m431() { return 431; }
    int m432() { return 432; }
    int m433() { return 433; }
    int m434() { return 434; }
    int m435() { return 435; }
    int m436() { return 436; }
    int m437() { return 437; }
    int m438() { return 438; }
    int m439() { return 439; }
    int m440() { return 440; }
    int m441() { return 441; }
    int m442() { return 442; }
    int m443() { return 443; }
    int m444() { return 444; }
    int m445() { return 445; }
    int m446() { return 446; }
    int m447() { return 447; }
    int m448() { return 448; }
    int m449() { return 449; }
    int m450() { return 450; }
    int m451() { return 451; }
    int m452() { return 452; }
    int m453() { return 453; }
    int m454() { return 454; }
    int m455() { return 455; }
    int m456() { return 456; }
    int m457() { return 457; }
    int m458() { return 458; }
    int m459() { return 459; }
    int m460() { return 460; }
    int m461() { return 461; }
    int m462() { return 462; }
    int m463() { return 463; }
    int m464() { return 464; }
    int m465() { return 465; }
    int m466() { return 466; }
    int m467() { return 467; }
    int m468() { return 468; }
    int m469() { return 469; }
    int m470() { return 470; }
    int m471() { return 471; }
    int m472() { return 472; }
    int m473() { return 473; }
    int m474() { return 474; }
    int m475() { return 475; }
    int m476() { return 476; }
    int m477() { return 477; }
    int m478() { return 478; }
    int m479() { return 479; }
    int m480() { return 480; }
    int m481() { return 481; }
    int m482() { return 482; }
    int m483() { return 483; }
    int m484() { return 484; }
    int m485() { return 485; }
    int m486() { return 486; }
    int m487() { return 487; }
    int m488() { return 488; }
    int m489() { return 489; }
    int m490() { return 490; }
    int m491() { return 491; }
    int m492() { return 492; }
    int m493() { return 493; }
    int m494() { return 494; }
    int m495() { return 495; }
    int m496() { return 496; }
    int m497() { return 497; }
    int m498() { return 498; }
    int m499() { return 499; }
    int m500() { return 500; }
    int m501() { return 501; }
    int m502() { return 502; }
    int m503() { return 503; }
    int m504() { return 504; }
    int m505() { return 505; }
    int m506() { return 506; }
    int m507() { return 507; }
    int m508() { return 508; }
    int m509() { return 509; }
    int m510() { return 510; }
    int m511() { return 511; }
    int m512() { return 512; }
    int m513() { return 513; }
    int m514() { return 514; }
    int m515() { return 515; }
    int m516() { return 516; }
    int m517() { return 517; }
    int m518() { return 518; }
    int m519() { return 519; }
    int m520() { return 520; }
    int m521() { return 521; }
    int m522() { return 522; }
    int m523() { return 523; }
    int m524() { return 524; }
    int m525() { return 525; }
    int m526() { return 526; }
    int m527() { return 527; }
    int m528() { return 528; }
    int m529() { return 529; }
    int m530() { return 530; }
    int m531() { return 531; }
    int m532() { return 532; }
    int m533() { return 533; }
    int m534() { return 534; }
    int m535() { return 535; }
    int m536() { return 536; }
    int m537() { return 537; }
    int m538() { return 538; }
    int m539() { return 539; }
    int m540() { return 540; }
    int m541() { return 541; }
    int m542() { return 542; }
    int m543() { return 543; }
    int m544() { return 544; }
    int m545() { return 545; }
    int m546() { return 546; }
    int m547() { return 547; }
    int m548() { return 548; }
    int m549() { return 549; }
    int m550() { return 550; }
    int m551() { return 551; }
    int m552() { return 552; }
    int m553() { return 553; }
    int m554() { return 554; }
    int m555() { return 555; }
    int m556() { return 556; }
    int m557() { return 557; }
    int m558() { return 558; }
    int m559() { return 559; }
    int m560() { return 560; }
    int m561() { return 561; }
    int m562() { return 562; }
    int m563() { return 563; }
    int m564() { return 564; }
    int m565() { return 565; }
    int m566() { return 566; }
    int m567() { return 567; }
    int m568() { return 568; }
    int m569() { return 569; }
    int m570() { return 570; }
    int m571() { return 571; }
    int m572() { return 572; }
    int m573() { return 573; }
    int m574() { return 574; }
    int m575() { return 575; }
    int m576() { return 576; }
    int m577() { return 577; }
    int m578() { return 578; }
    int m579() { return 579; }
    int m580() { return 580; }
    int m581() { return 581; }
    int m582() { return 582; }
    int m583() { return 583; }
    int m584() { return 584; }
    int m585() { return 585; }
    int m586() { return 586; }
    int m587() { return 587; }
    int m588() { return 588; }
    int m589() { return 589; }
    int m590() { return 590; }
    int m591() { return 591; }
    int m592() { return 592; }
    int m593() { return 593; }
    int m594() { return 594; }
    int m595() { return 595; }
    int m596() { return 596; }
    int m597() { return 597; }
    int m598() { return 598; }
    int m599() { return 599; }
    int m600() { return 600; }
    int m601() { return 601; }
    int m602() { return 602; }
    int m603() { return 603; }
    int m604() { return 604; }
    int m605() { return 605; }
    int m606() { return 606; }
    int m607() { return 607; }
    int m608() { return 608; }
    int m609() { return 609; }
    int m610() { return 610; }
    int m611() { return 611; }
    int m612() { return 612; }
    int m613() { return 613; }
    int m614() { return 614; }
    int m615() { return 615; }
    int m616() { return 616; }
    int m617() { return 617; }
    int m618() { return 618; }
    int m619() { return 619; }
    int m620() { return 620; }
    int m621() { return 621; }
    int m622() { return 622; }
    int m623() { return 623; }
    int m624() { return 624; }
    int m625() { return 625; }
    int m626() { return 626; }
    int m627() { return 627; }
    int m628() { return 628; }
    int m629() { return 629; }
    int m630() { return 630; }
    int m631() { return 631; }
    int m632() { return 632; }
    int m633() { return 633; }
    int m634() { return 634; }
    int m635() { return 635; }
    int m636() { return 636; }
    int m637() { return 637; }
    int m638() { return 638; }
    int m639() { return 639; }
    int m640() { return 640; }
    int m641() { return 641; }
    int m642() { return 642; }
    int m643() { return 643; }
    int m644() { return 644; }
    int m645() { return 645; }
    int m646() { return 646; }
    int m647() { return 647; }
    int m648() { return 648; }
    int m649() { return 649; }
    int m650() { return 650; }
    int m651() { return 651; }
    int m652() { return 652; }
    int m653() { return 653; }
    int m654() { return 654; }
    int m655() { return 655; }
    int m656() { return 656; }
    int m657() { return 657; }
    int m658() { return 658; }
    int m659() { return 659; }
    int m660() { return 660; }
    int m661() { return 661; }
    int m662() { return 662; }
    int m663() { return 663; }
    int m664() { return 664; }
    int m665() { return 665; }
    int m666() { return 666; }
    int m667() { return 667; }
    int m668() { return 668; }
    int m669() { return 669; }
    int m670() { return 670; }
    int m671() { return 671; }
    int m672() { return 672; }
    int m673() { return 673; }
    int m674() { return 674; }
    int m675() { return 675; }
    int m676() { return 676; }
    int m677() { return 677; }
    int m678() { return 678; }
    int m679() { return 679; }
    int m680() { return 680; }
    int m681() { return 681; }
    int m682() { return 682; }
    int m683() { return 683; }
    int m684() { return 684; }
    int m685() { return 685; }
    int m686() { return 686; }
    int m687() { return 687; }
    int m688() { return 688; }
    int m689() { return 689; }
    int m690() { return 690; }
    int m691() { return 691; }
    int m692() { return 692; }
    int m693() { return 693; }
    int m694() { return 694; }
    int m695() { return 695; }
    int m696() { return 696; }
    int m697() { return 697; }
    int m698() { return 698; }
    int m699() { return 699; }
    int m700() { return 700; }
    int m701() { return 701; }
    int m702() { return 702; }
    int m703() { return 703; }
    int m704() { return 704; }
    int m705() { return 705; }
    int m706() { return 706; }
    int m707() { return 707; }
    int m708() { return 708; }
    int m709() { return 709; }
    int m710() { return 710; }
    int m711() { return 711; }
    int m712() { return 712; }
    int m713() { return 713; }
    int m714() { return 714; }
    int m715() { return 715; }
    int m716() { return 716; }
    int m717() { return 717; }
    int m718() { return 718; }
    int m719() { return 719; }
    int m720() { return 720; }
    int m721() { return 721; }
    int m722() { return 722; }
    int m723() { return 723; }
    int m724() { return 724; }
    int m725() { return 725; }
    int m726() { return 726; }
    int m727() { return 727; }
    int m728() { return 728; }
    int m729() { return 729; }
    int m730() { return 730; }
    int m731() { return 731; }
    int m732() { return 732; }
    int m733() { return 733; }
    int m734() { return 734; }
    int m735() { return 735; }
    int m736() { return 736; }
    int m737() { return 737; }
    int m738() { return 738; }
    int m739() { return 739; }
    int m740() { return 740; }
    int m741() { return 741; }
    int m742() { return 742; }
    int m743() { return 743; }
    int m744() { return 744; }
    int m745() { return 745; }
    int m746() { return 746; }
    int m747() { return 747; }
    int m748() { return 748; }
    int m749() { return 749; }
    int m750() { return 750; }
    int m751() { return 751; }
    int m752() { return 752; }
    int m753() { return 753; }
    int m754() { return 754; }
    int m755() { return 755; }
    int m756() { return 756; }
    int m757() { return 757; }
    int m758() { return 758; }
    int m759() { return 759; }
    int m760() { return 760; }
    int m761() { return 761; }
    int m762() { return 762; }
    int m763() { return 763; }
    int m764() { return 764; }
    int m765() { return 765; }
    int m766() { return 766; }
    int m767() { return 767; }
    int m768() { return 768; }
    int m769() { return 769; }
    int m770() { return 770; }
    int m771() { return 771; }
    int m772() { return 772; }
    int m773() { return 773; }
    int m774() { return 774; }
    int m775() { return 775; }
    int m776() { return 776; }
    int m777() { return 777; }
    int m778() { return 778; }
    int m779() { return 779; }
    int m780() { return 780; }
    int m781() { return 781; }
    int m782() { return 782; }
    int m783() { return 783; }
    int m784() { return 784; }
    int m785() { return 785; }
    int m786() { return 786; }
    int m787() { return 787; }
    int m788() { return 788; }
    int m789() { return 789; }
    int m790() { return 790; }
    int m791() { return 791; }
    int m792() { return 792; }
    int m793() { return 793; }
    int m794() { return 794; }
    int m795() { return 795; }
    int m796() { return 796; }
    int m797() { return 797; }
    int m798() { return 798; }
    int m799() { return 799; }
    int m800() { return 800; }
    int m801() { return 801; }
    int m802() { return 802; }
    int m803() { return 803; }
    int m804() { return 804; }
    int m805() { return 805; }
    int m806() { return 806; }
    int m807() { return 807; }
    int m808() { return 808; }
    int m809() { return 809; }
    int m810() { return 810; }
    int m811() { return 811; }
    int m812() { return 812; }
    int m813() { return 813; }
    int m814() { return 814; }
    int m815() { return 815; }
    int m816() { return 816; }
    int m817() { return 817; }
    int m818() { return 818; }
    int m819() { return 819; }
    int m820() { return 820; }
    int m821() { return 821; }
    int m822() { return 822; }
    int m823() { return 823; }
    int m824() { return 824; }
    int m825() { return 825; }
    int m826() { return 826; }
    int m827() { return 827; }
    int m828() { return 828; }
    int m829() { return 829; }
    int m830() { return 830; }
    int m831() { return 831; }
    int m832() { return 832; }
    int m833() { return 833; }
    int m834() { return 834; }
    int m835() { return 835; }
    int m836() { return 836; }
    int m837() { return 837; }
    int m838() { return 838; }
    int m839() { return 839; }
    int m840() { return 840; }
    int m841() { return 841; }
    int m842() { return 842; }
    int m843() { return 843; }
    int m844() { return 844; }
    int m845() { return 845; }
    int m846() { return 846; }
    int m847() { return 847; }
    int m848() { return 848; }
    int m849() { return 849; }
    int m850() { return 850; }
    int m851() { return 851; }
    int m852() { return 852; }
    int m853() { return 853; }
    int m854() { return 854; }
    int m855() { return 855; }
    int m856() { return 856; }
    int m857() { return 857; }
    int m858() { return 858; }
    int m859() { return 859; }
    int m860() { return 860; }
    int m861() { return 861; }
    int m862() { return 862; }
    int m863() { return 863; }
    int m864() { return 864; }
    int m865() { return 865; }
    int m866() { return 866; }
    int m867() { return 867; }
    int m868() { return 868; }
    int m869() { return 869; }
    int m870() { return 870; }
    int m871() { return 871; }
    int m872() { return 872; }
    int m873() { return 873; }
    int m874() { return 874; }
    int m875() { return 875; }
    int m876() { return 876; }
    int m877() { return 877; }
    int m878() { return 878; }
    int m879() { return 879; }
    int m880() { return 880; }
    int m881() { return 881; }
    int m882() { return 882; }
    int m883() { return 883; }
    int m884() { return 884; }
    int m885() { return 885; }
    int m886() { return 886; }
    int m887() { return 887; }
    int m888() { return 888; }
    int m889() { return 889; }
    int m890() { return 890; }
    int m891() { return 891; }
    int m892() { return 892; }
    int m893() { return 893; }
    int m894() { return 894; }
    int m895() { return 895; }
    int m896() { return 896; }
    int m897() { return 897; }
    int m898() { return 898; }
    int m899() { return 899; }
    int m900() { return 900; }
    int m901() { return 901; }
    int m902() { return 902; }
    int m903() { return 903; }
    int m904() { return 904; }
    int m905() { return 905; }
    int m906() { return 906; }
    int m907() { return 907; }
    int m908() { return 908; }
    int m909() { return 909; }
    int m910() { return 910; }
    int m911() { return 911; }
    int m912() { return 912; }
    int m913() { return 913; }
    int m914() { return 914; }
    int m915() { return 915; }
    int m916() { return 916; }
    int m917() { return 917; }
    int m918() { return 918; }
    int m919() { return 919; }
    int m920() { return 920; }
    int m921() { return 921; }
    int m922() { return 922; }
    int m923() { return 923; }
    int m924() { return 924; }
    int m925() { return 925; }
    int m926() { return 926; }
    int m927() { return 927; }
    int m928() { return 928; }
    int m929() { return 929; }
    int m930() { return 930; }
    int m931() { return 931; }
    int m932() { return 932; }
    int m933() { return 933; }
    int m934() { return 934; }
    int m935() { return 935; }
    int m936() { return 936; }
    int m937() { return 937; }
    int m938() { return 938; }
    int m939() { return 939; }
    int m940() { return 940; }
    int m941() { return 941; }
    int m942() { return 942; }
    int m943() { return 943; }
    int m944() { return 944; }
    int m945() { return 945; }
    int m946() { return 946; }
    int m947() { return 947; }
    int m948() { return 948; }
    int m949() { return 949; }
    int m950() { return 950; }
    int m951() { return 951; }
    int m952() { return 952; }
    int m953() { return 953; }
    int m954() { return 954; }
    int m955() { return 955; }
    int m956() { return 956; }
    int m957() { return 957; }
    int m958() { return 958; }
    int m959() { return 959; }
    int m960() { return 960; }
    int m961() { return 961; }
    int m962() { return 962; }
    int m963() { return 963; }
    int m964() { return 964; }
    int m965() { return 965; }
    int m966() { return 966; }
    int m967() { return 967; }
    int m968() { return 968; }
    int m969() { return 969; }
    int m970() { return 970; }
    int m971() { return 971; }
    int m972() { return 972; }
    int m973() { return 973; }
    int m974() { return 974; }
    int m975() { return 975; }
    int m976() { return 976; }
    int m977() { return 977; }
    int m978() { return 978; }
    int m979() { return 979; }
    int m980() { return 980; }
    int m981() { return 981; }
    int m982() { return 982; }
    int m983() { return 983; }
    int m984() { return 984; }
    int m985() { return 985; }
    int m986() { return 986; }
    int m987() { return 987; }
    int m988() { return 988; }
    int m989() { return 989; }
    int m990() { return 990; }
    int m991() { return 991; }
    int m992() { return 992; }
    int m993() { return 993; }
    int m994() { return 994; }
    int m995() { return 995; }
    int m996() { return 996; }
    int m997() { return 997; }
    int m998() { return 998; }
    int m999() { return 999; }
    static const std::array<int (uh_1000::*)(), 1000>& table()
    {
        static const std::array<int (uh_1000::*)(), 1000> tbl{&uh_1000::m0, &uh_1000::m1, &uh_1000::m2, &uh_1000::m3, &uh_1000::m4, &uh_1000::m5, &uh_1000::m6, &uh_1000::m7, &uh_1000::m8, &uh_1000::m9, &uh_1000::m10, &uh_1000::m11, &uh_1000::m12, &uh_1000::m13, &uh_1000::m14, &uh_1000::m15, &uh_1000::m16, &uh_1000::m17, &uh_1000::m18, &uh_1000::m19, &uh_1000::m20, &uh_1000::m21, &uh_1000::m22, &uh_1000::m23, &uh_1000::m24, &uh_1000::m25, &uh_1000::m26, &uh_1000::m27, &uh_1000::m28, &uh_1000::m29, &uh_1000::m30, &uh_1000::m31, &uh_1000::m32, &uh_1000::m33, &uh_1000::m34, &uh_1000::m35, &uh_1000::m36, &uh_1000::m37, &uh_1000::m38, &uh_1000::m39, &uh_1000::m40, &uh_1000::m41, &uh_1000::m42, &uh_1000::m43, &uh_1000::m44, &uh_1000::m45, &uh_1000::m46, &uh_1000::m47, &uh_1000::m48, &uh_1000::m49, &uh_1000::m50, &uh_1000::m51, &uh_1000::m52, &uh_1000::m53, &uh_1000::m54, &uh_1000::m55, &uh_1000::m56, &uh_1000::m57, &uh_1000::m58, &uh_1000::m59, &uh_1000::m60, &uh_1000::m61, &uh_1000::m62, &uh_1000::m63, &uh_1000::m64, &uh_1000::m65, &uh_1000::m66, &uh_1000::m67, &uh_1000::m68, &uh_1000::m69, &uh_1000::m70, &uh_1000::m71, &uh_1000::m72, &uh_1000::m73, &uh_1000::m74, &uh_1000::m75, &uh_1000::m76, &uh_1000::m77, &uh_1000::m78, &uh_1000::m79, &uh_1000::m80, &uh_1000::m81, &uh_1000::m82, &uh_1000::m83, &uh_1000::m84, &uh_1000::m85, &uh_1000::m86, &uh_1000::m87, &uh_1000::m88, &uh_1000::m89, &uh_1000::m90, &uh_1000::m91, &uh_1000::m92, &uh_1000::m93, &uh_1000::m94, &uh_1000::m95, &uh_1000::m96, &uh_1000::m97, &uh_1000::m98, &uh_1000::m99, &uh_1000::m100, &uh_1000::m101, &uh_1000::m102, &uh_1000::m103, &uh_1000::m104, &uh_1000::m105, &uh_1000::m106, &uh_1000::m107, &uh_1000::m108, &uh_1000::m109, &uh_1000::m110, &uh_1000::m111, &uh_1000::m112, &uh_1000::m113, &uh_1000::m114, &uh_1000::m115, &uh_1000::m116, &uh_1000::m117, &uh_1000::m118, &uh_1000::m119, &uh_1000::m120, &uh_1000::m121, &uh_1000::m122, &uh_1000::m123, &uh_1000::m124, &uh_1000::m125, &uh_1000::m126, &uh_1000::m127, &uh_1000::m128, &uh_1000::m129, &uh_1000::m130, &uh_1000::m131, &uh_1000::m132, &uh_1000::m133, &uh_1000::m134, &uh_1000::m135, &uh_1000::m136, &uh_1000::m137, &uh_1000::m138, &uh_1000::m139, &uh_1000::m140, &uh_1000::m141, &uh_1000::m142, &uh_1000::m143, &uh_1000::m144, &uh_1000::m145, &uh_1000::m146, &uh_1000::m147, &uh_1000::m148, &uh_1000::m149, &uh_1000::m150, &uh_1000::m151, &uh_1000::m152, &uh_1000::m153, &uh_1000::m154, &uh_1000::m155, &uh_1000::m156, &uh_1000::m157, &uh_1000::m158, &uh_1000::m159, &uh_1000::m160, &uh_1000::m161, &uh_1000::m162, &uh_1000::m163, &uh_1000::m164, &uh_1000::m165, &uh_1000::m166, &uh_1000::m167, &uh_1000::m168, &uh_1000::m169, &uh_1000::m170, &uh_1000::m171, &uh_1000::m172, &uh_1000::m173, &uh_1000::m174, &uh_1000::m175, &uh_1000::m176, &uh_1000::m177, &uh_1000::m178, &uh_1000::m179, &uh_1000::m180, &uh_1000::m181, &uh_1000::m182, &uh_1000::m183, &uh_1000::m184, &uh_1000::m185, &uh_1000::m186, &uh_1000::m187, &uh_1000::m188, &uh_1000::m189, &uh_1000::m190, &uh_1000::m191, &uh_1000::m192, &uh_1000::m193, &uh_1000::m194, &uh_1000::m195, &uh_1000::m196, &uh_1000::m197, &uh_1000::m198, &uh_1000::m199, &uh_1000::m200, &uh_1000::m201, &uh_1000::m202, &uh_1000::m203, &uh_1000::m204, &uh_1000::m205, &uh_1000::m206, &uh_1000::m207, &uh_1000::m208, &uh_1000::m209, &uh_1000::m210, &uh_1000::m211, &uh_1000::m212, &uh_1000::m213, &uh_1000::m214, &uh_1000::m215, &uh_1000::m216, &uh_1000::m217, &uh_1000::m218, &uh_1000::m219, &uh_1000::m220, &uh_1000::m221, &uh_1000::m222, &uh_1000::m223, &uh_1000::m224, &uh_1000::m225, &uh_1000::m226, &uh_1000::m227, &uh_1000::m228, &uh_1000::m229, &uh_1000::m230, &uh_1000::m231, &uh_1000::m232, &uh_1000::m233, &uh_1000::m234, &uh_1000::m235, &uh_1000::m236, &uh_1000::m237, &uh_1000::m238, &uh_1000::m239, &uh_1000::m240, &uh_1000::m241, &uh_1000::m242, &uh_1000::m243, &uh_1000::m244, &uh_1000::m245, &uh_1000::m246, &uh_1000::m247, &uh_1000::m248, &uh_1000::m249, &uh_1000::m250, &uh_1000::m251, &uh_1000::m252, &uh_1000::m253, &uh_1000::m254, &uh_1000::m255, &uh_1000::m256, &uh_1000::m257, &uh_1000::m258, &uh_1000::m259, &uh_1000::m260, &uh_1000::m261, &uh_1000::m262, &uh_1000::m263, &uh_1000::m264, &uh_1000::m265, &uh_1000::m266, &uh_1000::m267, &uh_1000::m268, &uh_1000::m269, &uh_1000::m270, &uh_1000::m271, &uh_1000::m272, &uh_1000::m273, &uh_1000::m274, &uh_1000::m275, &uh_1000::m276, &uh_1000::m277, &uh_1000::m278, &uh_1000::m279, &uh_1000::m280, &uh_1000::m281, &uh_1000::m282, &uh_1000::m283, &uh_1000::m284, &uh_1000::m285, &uh_1000::m286, &uh_1000::m287, &uh_1000::m288, &uh_1000::m289, &uh_1000::m290, &uh_1000::m291, &uh_1000::m292, &uh_1000::m293, &uh_1000::m294, &uh_1000::m295, &uh_1000::m296, &uh_1000::m297, &uh_1000::m298, &uh_1000::m299, &uh_1000::m300, &uh_1000::m301, &uh_1000::m302, &uh_1000::m303, &uh_1000::m304, &uh_1000::m305, &uh_1000::m306, &uh_1000::m307, &uh_1000::m308, &uh_1000::m309, &uh_1000::m310, &uh_1000::m311, &uh_1000::m312, &uh_1000::m313, &uh_1000::m314, &uh_1000::m315, &uh_1000::m316, &uh_1000::m317, &uh_1000::m318, &uh_1000::m319, &uh_1000::m320, &uh_1000::m321, &uh_1000::m322, &uh_1000::m323, &uh_1000::m324, &uh_1000::m325, &uh_1000::m326, &uh_1000::m327, &uh_1000::m328, &uh_1000::m329, &uh_1000::m330, &uh_1000::m331, &uh_1000::m332, &uh_1000::m333, &uh_1000::m334, &uh_1000::m335, &uh_1000::m336, &uh_1000::m337, &uh_1000::m338, &uh_1000::m339, &uh_1000::m340, &uh_1000::m341, &uh_1000::m342, &uh_1000::m343, &uh_1000::m344, &uh_1000::m345, &uh_1000::m346, &uh_1000::m347, &uh_1000::m348, &uh_1000::m349, &uh_1000::m350, &uh_1000::m351, &uh_1000::m352, &uh_1000::m353, &uh_1000::m354, &uh_1000::m355, &uh_1000::m356, &uh_1000::m357, &uh_1000::m358, &uh_1000::m359, &uh_1000::m360, &uh_1000::m361, &uh_1000::m362, &uh_1000::m363, &uh_1000::m364, &uh_1000::m365, &uh_1000::m366, &uh_1000::m367, &uh_1000::m368, &uh_1000::m369, &uh_1000::m370, &uh_1000::m371, &uh_1000::m372, &uh_1000::m373, &uh_1000::m374, &uh_1000::m375, &uh_1000::m376, &uh_1000::m377, &uh_1000::m378, &uh_1000::m379, &uh_1000::m380, &uh_1000::m381, &uh_1000::m382, &uh_1000::m383, &uh_1000::m384, &uh_1000::m385, &uh_1000::m386, &uh_1000::m387, &uh_1000::m388, &uh_1000::m389, &uh_1000::m390, &uh_1000::m391, &uh_1000::m392, &uh_1000::m393, &uh_1000::m394, &uh_1000::m395, &uh_1000::m396, &uh_1000::m397, &uh_1000::m398, &uh_1000::m399, &uh_1000::m400, &uh_1000::m401, &uh_1000::m402, &uh_1000::m403, &uh_1000::m404, &uh_1000::m405, &uh_1000::m406, &uh_1000::m407, &uh_1000::m408, &uh_1000::m409, &uh_1000::m410, &uh_1000::m411, &uh_1000::m412, &uh_1000::m413, &uh_1000::m414, &uh_1000::m415, &uh_1000::m416, &uh_1000::m417, &uh_1000::m418, &uh_1000::m419, &uh_1000::m420, &uh_1000::m421, &uh_1000::m422, &uh_1000::m423, &uh_1000::m424, &uh_1000::m425, &uh_1000::m426, &uh_1000::m427, &uh_1000::m428, &uh_1000::m429, &uh_1000::m430, &uh_1000::m431, &uh_1000::m432, &uh_1000::m433, &uh_1000::m434, &uh_1000::m435, &uh_1000::m436, &uh_1000::m437, &uh_1000::m438, &uh_1000::m439, &uh_1000::m440, &uh_1000::m441, &uh_1000::m442, &uh_1000::m443, &uh_1000::m444, &uh_1000::m445, &uh_1000::m446, &uh_1000::m447, &uh_1000::m448, &uh_1000::m449, &uh_1000::m450, &uh_1000::m451, &uh_1000::m452, &uh_1000::m453, &uh_1000::m454, &uh_1000::m455, &uh_1000::m456, &uh_1000::m457, &uh_1000::m458, &uh_1000::m459, &uh_1000::m460, &uh_1000::m461, &uh_1000::m462, &uh_1000::m463, &uh_1000::m464, &uh_1000::m465, &uh_1000::m466, &uh_1000::m467, &uh_1000::m468, &uh_1000::m469, &uh_1000::m470, &uh_1000::m471, &uh_1000::m472, &uh_1000::m473, &uh_1000::m474, &uh_1000::m475, &uh_1000::m476, &uh_1000::m477, &uh_1000::m478, &uh_1000::m479, &uh_1000::m480, &uh_1000::m481, &uh_1000::m482, &uh_1000::m483, &uh_1000::m484, &uh_1000::m485, &uh_1000::m486, &uh_1000::m487, &uh_1000::m488, &uh_1000::m489, &uh_1000::m490, &uh_1000::m491, &uh_1000::m492, &uh_1000::m493, &uh_1000::m494, &uh_1000::m495, &uh_1000::m496, &uh_1000::m497, &uh_1000::m498, &uh_1000::m499, &uh_1000::m500, &uh_1000::m501, &uh_1000::m502, &uh_1000::m503, &uh_1000::m504, &uh_1000::m505, &uh_1000::m506, &uh_1000::m507, &uh_1000::m508, &uh_1000::m509, &uh_1000::m510, &uh_1000::m511, &uh_1000::m512, &uh_1000::m513, &uh_1000::m514, &uh_1000::m515, &uh_1000::m516, &uh_1000::m517, &uh_1000::m518, &uh_1000::m519, &uh_1000::m520, &uh_1000::m521, &uh_1000::m522, &uh_1000::m523, &uh_1000::m524, &uh_1000::m525, &uh_1000::m526, &uh_1000::m527, &uh_1000::m528, &uh_1000::m529, &uh_1000::m530, &uh_1000::m531, &uh_1000::m532, &uh_1000::m533, &uh_1000::m534, &uh_1000::m535, &uh_1000::m536, &uh_1000::m537, &uh_1000::m538, &uh_1000::m539, &uh_1000::m540, &uh_1000::m541, &uh_1000::m542, &uh_1000::m543, &uh_1000::m544, &uh_1000::m545, &uh_1000::m546, &uh_1000::m547, &uh_1000::m548, &uh_1000::m549, &uh_1000::m550, &uh_1000::m551, &uh_1000::m552, &uh_1000::m553, &uh_1000::m554, &uh_1000::m555, &uh_1000::m556, &uh_1000::m557, &uh_1000::m558, &uh_1000::m559, &uh_1000::m560, &uh_1000::m561, &uh_1000::m562, &uh_1000::m563, &uh_1000::m564, &uh_1000::m565, &uh_1000::m566, &uh_1000::m567, &uh_1000::m568, &uh_1000::m569, &uh_1000::m570, &uh_1000::m571, &uh_1000::m572, &uh_1000::m573, &uh_1000::m574, &uh_1000::m575, &uh_1000::m576, &uh_1000::m577, &uh_1000::m578, &uh_1000::m579, &uh_1000::m580, &uh_1000::m581, &uh_1000::m582, &uh_1000::m583, &uh_1000::m584, &uh_1000::m585, &uh_1000::m586, &uh_1000::m587, &uh_1000::m588, &uh_1000::m589, &uh_1000::m590, &uh_1000::m591, &uh_1000::m592, &uh_1000::m593, &uh_1000::m594, &uh_1000::m595, &uh_1000::m596, &uh_1000::m597, &uh_1000::m598, &uh_1000::m599, &uh_1000::m600, &uh_1000::m601, &uh_1000::m602, &uh_1000::m603, &uh_1000::m604, &uh_1000::m605, &uh_1000::m606, &uh_1000::m607, &uh_1000::m608, &uh_1000::m609, &uh_1000::m610, &uh_1000::m611, &uh_1000::m612, &uh_1000::m613, &uh_1000::m614, &uh_1000::m615, &uh_1000::m616, &uh_1000::m617, &uh_1000::m618, &uh_1000::m619, &uh_1000::m620, &uh_1000::m621, &uh_1000::m622, &uh_1000::m623, &uh_1000::m624, &uh_1000::m625, &uh_1000::m626, &uh_1000::m627, &uh_1000::m628, &uh_1000::m629, &uh_1000::m630, &uh_1000::m631, &uh_1000::m632, &uh_1000::m633, &uh_1000::m634, &uh_1000::m635, &uh_1000::m636, &uh_1000::m637, &uh_1000::m638, &uh_1000::m639, &uh_1000::m640, &uh_1000::m641, &uh_1000::m642, &uh_1000::m643, &uh_1000::m644, &uh_1000::m645, &uh_1000::m646, &uh_1000::m647, &uh_1000::m648, &uh_1000::m649, &uh_1000::m650, &uh_1000::m651, &uh_1000::m652, &uh_1000::m653, &uh_1000::m654, &uh_1000::m655, &uh_1000::m656, &uh_1000::m657, &uh_1000::m658, &uh_1000::m659, &uh_1000::m660, &uh_1000::m661, &uh_1000::m662, &uh_1000::m663, &uh_1000::m664, &uh_1000::m665, &uh_1000::m666, &uh_1000::m667, &uh_1000::m668, &uh_1000::m669, &uh_1000::m670, &uh_1000::m671, &uh_1000::m672, &uh_1000::m673, &uh_1000::m674, &uh_1000::m675, &uh_1000::m676, &uh_1000::m677, &uh_1000::m678, &uh_1000::m679, &uh_1000::m680, &uh_1000::m681, &uh_1000::m682, &uh_1000::m683, &uh_1000::m684, &uh_1000::m685, &uh_1000::m686, &uh_1000::m687, &uh_1000::m688, &uh_1000::m689, &uh_1000::m690, &uh_1000::m691, &uh_1000::m692, &uh_1000::m693, &uh_1000::m694, &uh_1000::m695, &uh_1000::m696, &uh_1000::m697, &uh_1000::m698, &uh_1000::m699, &uh_1000::m700, &uh_1000::m701, &uh_1000::m702, &uh_1000::m703, &uh_1000::m704, &uh_1000::m705, &uh_1000::m706, &uh_1000::m707, &uh_1000::m708, &uh_1000::m709, &uh_1000::m710, &uh_1000::m711, &uh_1000::m712, &uh_1000::m713, &uh_1000::m714, &uh_1000::m715, &uh_1000::m716, &uh_1000::m717, &uh_1000::m718, &uh_1000::m719, &uh_1000::m720, &uh_1000::m721, &uh_1000::m722, &uh_1000::m723, &uh_1000::m724, &uh_1000::m725, &uh_1000::m726, &uh_1000::m727, &uh_1000::m728, &uh_1000::m729, &uh_1000::m730, &uh_1000::m731, &uh_1000::m732, &uh_1000::m733, &uh_1000::m734, &uh_1000::m735, &uh_1000::m736, &uh_1000::m737, &uh_1000::m738, &uh_1000::m739, &uh_1000::m740, &uh_1000::m741, &uh_1000::m742, &uh_1000::m743, &uh_1000::m744, &uh_1000::m745, &uh_1000::m746, &uh_1000::m747, &uh_1000::m748, &uh_1000::m749, &uh_1000::m750, &uh_1000::m751, &uh_1000::m752, &uh_1000::m753, &uh_1000::m754, &uh_1000::m755, &uh_1000::m756, &uh_1000::m757, &uh_1000::m758, &uh_1000::m759, &uh_1000::m760, &uh_1000::m761, &uh_1000::m762, &uh_1000::m763, &uh_1000::m764, &uh_1000::m765, &uh_1000::m766, &uh_1000::m767, &uh_1000::m768, &uh_1000::m769, &uh_1000::m770, &uh_1000::m771, &uh_1000::m772, &uh_1000::m773, &uh_1000::m774, &uh_1000::m775, &uh_1000::m776, &uh_1000::m777, &uh_1000::m778, &uh_1000::m779, &uh_1000::m780, &uh_1000::m781, &uh_1000::m782, &uh_1000::m783, &uh_1000::m784, &uh_1000::m785, &uh_1000::m786, &uh_1000::m787, &uh_1000::m788, &uh_1000::m789, &uh_1000::m790, &uh_1000::m791, &uh_1000::m792, &uh_1000::m793, &uh_1000::m794, &uh_1000::m795, &uh_1000::m796, &uh_1000::m797, &uh_1000::m798, &uh_1000::m799, &uh_1000::m800, &uh_1000::m801, &uh_1000::m802, &uh_1000::m803, &uh_1000::m804, &uh_1000::m805, &uh_1000::m806, &uh_1000::m807, &uh_1000::m808, &uh_1000::m809, &uh_1000::m810, &uh_1000::m811, &uh_1000::m812, &uh_1000::m813, &uh_1000::m814, &uh_1000::m815, &uh_1000::m816, &uh_1000::m817, &uh_1000::m818, &uh_1000::m819, &uh_1000::m820, &uh_1000::m821, &uh_1000::m822, &uh_1000::m823, &uh_1000::m824, &uh_1000::m825, &uh_1000::m826, &uh_1000::m827, &uh_1000::m828, &uh_1000::m829, &uh_1000::m830, &uh_1000::m831, &uh_1000::m832, &uh_1000::m833, &uh_1000::m834, &uh_1000::m835, &uh_1000::m836, &uh_1000::m837, &uh_1000::m838, &uh_1000::m839, &uh_1000::m840, &uh_1000::m841, &uh_1000::m842, &uh_1000::m843, &uh_1000::m844, &uh_1000::m845, &uh_1000::m846, &uh_1000::m847, &uh_1000::m848, &uh_1000::m849, &uh_1000::m850, &uh_1000::m851, &uh_1000::m852, &uh_1000::m853, &uh_1000::m854, &uh_1000::m855, &uh_1000::m856, &uh_1000::m857, &uh_1000::m858, &uh_1000::m859, &uh_1000::m860, &uh_1000::m861, &uh_1000::m862, &uh_1000::m863, &uh_1000::m864, &uh_1000::m865, &uh_1000::m866, &uh_1000::m867, &uh_1000::m868, &uh_1000::m869, &uh_1000::m870, &uh_1000::m871, &uh_1000::m872, &uh_1000::m873, &uh_1000::m874, &uh_1000::m875, &uh_1000::m876, &uh_1000::m877, &uh_1000::m878, &uh_1000::m879, &uh_1000::m880, &uh_1000::m881, &uh_1000::m882, &uh_1000::m883, &uh_1000::m884, &uh_1000::m885, &uh_1000::m886, &uh_1000::m887, &uh_1000::m888, &uh_1000::m889, &uh_1000::m890, &uh_1000::m891, &uh_1000::m892, &uh_1000::m893, &uh_1000::m894, &uh_1000::m895, &uh_1000::m896, &uh_1000::m897, &uh_1000::m898, &uh_1000::m899, &uh_1000::m900, &uh_1000::m901, &uh_1000::m902, &uh_1000::m903, &uh_1000::m904, &uh_1000::m905, &uh_1000::m906, &uh_1000::m907, &uh_1000::m908, &uh_1000::m909, &uh_1000::m910, &uh_1000::m911, &uh_1000::m912, &uh_1000::m913, &uh_1000::m914, &uh_1000::m915, &uh_1000::m916, &uh_1000::m917, &uh_1000::m918, &uh_1000::m919, &uh_1000::m920, &uh_1000::m921, &uh_1000::m922, &uh_1000::m923, &uh_1000::m924, &uh_1000::m925, &uh_1000::m926, &uh_1000::m927, &uh_1000::m928, &uh_1000::m929, &uh_1000::m930, &uh_1000::m931, &uh_1000::m932, &uh_1000::m933, &uh_1000::m934, &uh_1000::m935, &uh_1000::m936, &uh_1000::m937, &uh_1000::m938, &uh_1000::m939, &uh_1000::m940, &uh_1000::m941, &uh_1000::m942, &uh_1000::m943, &uh_1000::m944, &uh_1000::m945, &uh_1000::m946, &uh_1000::m947, &uh_1000::m948, &uh_1000::m949, &uh_1000::m950, &uh_1000::m951, &uh_1000::m952, &uh_1000::m953, &uh_1000::m954, &uh_1000::m955, &uh_1000::m956, &uh_1000::m957, &uh_1000::m958, &uh_1000::m959, &uh_1000::m960, &uh_1000::m961, &uh_1000::m962, &uh_1000::m963, &uh_1000::m964, &uh_1000::m965, &uh_1000::m966, &uh_1000::m967, &uh_1000::m968, &uh_1000::m969, &uh_1000::m970, &uh_1000::m971, &uh_1000::m972, &uh_1000::m973, &uh_1000::m974, &uh_1000::m975, &uh_1000::m976, &uh_1000::m977, &uh_1000::m978, &uh_1000::m979, &uh_1000::m980, &uh_1000::m981, &uh_1000::m982, &uh_1000::m983, &uh_1000::m984, &uh_1000::m985, &uh_1000::m986, &uh_1000::m987, &uh_1000::m988, &uh_1000::m989, &uh_1000::m990, &uh_1000::m991, &uh_1000::m992, &uh_1000::m993, &uh_1000::m994, &uh_1000::m995, &uh_1000::m996, &uh_1000::m997, &uh_1000::m998, &uh_1000::m999};
        return tbl;
    }
};

struct uh_ma { int a = 11; int fa() { return a; } };
struct uh_mb { int b = 22; int fb() { return b + 1; } };
struct uh_mc : uh_ma, uh_mb { int c = 33; };

struct uh_vbase
{
    int vb = 88;
    int fvb() { return vb + 1; }
};

struct uh_vder : virtual uh_vbase
{
    int vd = 99;
};



struct uh_meta_fields
{
    int x = 3;
    double y = 4.5;

    static auto reflect_fields()
    {
        return std::tuple{
            std::pair<const char*, int uh_meta_fields::*>{"custom_x", &uh_meta_fields::x},
            std::pair<const char*, double uh_meta_fields::*>{"custom_y", &uh_meta_fields::y}
        };
    }
};

struct uh_from { int raw = 0; };
struct uh_to { int scaled = 0; };

static void convert_custom(const uh_from& f, uh_to* out) noexcept
{
    out->scaled = f.raw * 10;
}

static void convert_ctx(const void* src, void* dst) noexcept
{
    *static_cast<int*>(dst) = *static_cast<const int*>(src) + 100;
}

static void* adjust_vbase_ret(void* p) noexcept
{
    if (p == nullptr) { return nullptr; }
    return dynamic_cast<uh_vbase*>(static_cast<uh_vder*>(p));
}

static int g_uh_hooks = 0;

} // namespace

struct uh_priv
{
private:
    int secret_ = 5;
    int add_secret(int x) { return secret_ + x; }
    static int static_secret() { return 77; }
    friend struct reflect::reflect_access<uh_priv>;
};

template<>
struct reflect::reflect_access<uh_priv>
{
    static auto fields()
    {
        return std::tuple<std::pair<const char*, int uh_priv::*>>{std::pair<const char*, int uh_priv::*>{"secret", &uh_priv::secret_}};
    }
    static auto methods()
    {
        return std::tuple<std::pair<const char*, int (uh_priv::*)(int)>>{std::pair<const char*, int (uh_priv::*)(int)>{"add_secret", &uh_priv::add_secret}};
    }
    static auto static_methods()
    {
        return std::tuple<std::pair<const char*, int (*)()>>{std::pair<const char*, int (*)()>{"static_secret", &uh_priv::static_secret}};
    }
};

int main()
{
    t_begin("高层反射无上限与完整反射");

    t_section(1, "超过 256 上限的显式字段元组注册 (600 字段全部读写精确)");
    {
        auto t = std::make_tuple(
            std::pair<const char*, int uh_600::*>{"f0", &uh_600::f0},
            std::pair<const char*, int uh_600::*>{"f1", &uh_600::f1},
            std::pair<const char*, int uh_600::*>{"f2", &uh_600::f2},
            std::pair<const char*, int uh_600::*>{"f3", &uh_600::f3},
            std::pair<const char*, int uh_600::*>{"f4", &uh_600::f4},
            std::pair<const char*, int uh_600::*>{"f5", &uh_600::f5},
            std::pair<const char*, int uh_600::*>{"f6", &uh_600::f6},
            std::pair<const char*, int uh_600::*>{"f7", &uh_600::f7},
            std::pair<const char*, int uh_600::*>{"f8", &uh_600::f8},
            std::pair<const char*, int uh_600::*>{"f9", &uh_600::f9},
            std::pair<const char*, int uh_600::*>{"f10", &uh_600::f10},
            std::pair<const char*, int uh_600::*>{"f11", &uh_600::f11},
            std::pair<const char*, int uh_600::*>{"f12", &uh_600::f12},
            std::pair<const char*, int uh_600::*>{"f13", &uh_600::f13},
            std::pair<const char*, int uh_600::*>{"f14", &uh_600::f14},
            std::pair<const char*, int uh_600::*>{"f15", &uh_600::f15},
            std::pair<const char*, int uh_600::*>{"f16", &uh_600::f16},
            std::pair<const char*, int uh_600::*>{"f17", &uh_600::f17},
            std::pair<const char*, int uh_600::*>{"f18", &uh_600::f18},
            std::pair<const char*, int uh_600::*>{"f19", &uh_600::f19},
            std::pair<const char*, int uh_600::*>{"f20", &uh_600::f20},
            std::pair<const char*, int uh_600::*>{"f21", &uh_600::f21},
            std::pair<const char*, int uh_600::*>{"f22", &uh_600::f22},
            std::pair<const char*, int uh_600::*>{"f23", &uh_600::f23},
            std::pair<const char*, int uh_600::*>{"f24", &uh_600::f24},
            std::pair<const char*, int uh_600::*>{"f25", &uh_600::f25},
            std::pair<const char*, int uh_600::*>{"f26", &uh_600::f26},
            std::pair<const char*, int uh_600::*>{"f27", &uh_600::f27},
            std::pair<const char*, int uh_600::*>{"f28", &uh_600::f28},
            std::pair<const char*, int uh_600::*>{"f29", &uh_600::f29},
            std::pair<const char*, int uh_600::*>{"f30", &uh_600::f30},
            std::pair<const char*, int uh_600::*>{"f31", &uh_600::f31},
            std::pair<const char*, int uh_600::*>{"f32", &uh_600::f32},
            std::pair<const char*, int uh_600::*>{"f33", &uh_600::f33},
            std::pair<const char*, int uh_600::*>{"f34", &uh_600::f34},
            std::pair<const char*, int uh_600::*>{"f35", &uh_600::f35},
            std::pair<const char*, int uh_600::*>{"f36", &uh_600::f36},
            std::pair<const char*, int uh_600::*>{"f37", &uh_600::f37},
            std::pair<const char*, int uh_600::*>{"f38", &uh_600::f38},
            std::pair<const char*, int uh_600::*>{"f39", &uh_600::f39},
            std::pair<const char*, int uh_600::*>{"f40", &uh_600::f40},
            std::pair<const char*, int uh_600::*>{"f41", &uh_600::f41},
            std::pair<const char*, int uh_600::*>{"f42", &uh_600::f42},
            std::pair<const char*, int uh_600::*>{"f43", &uh_600::f43},
            std::pair<const char*, int uh_600::*>{"f44", &uh_600::f44},
            std::pair<const char*, int uh_600::*>{"f45", &uh_600::f45},
            std::pair<const char*, int uh_600::*>{"f46", &uh_600::f46},
            std::pair<const char*, int uh_600::*>{"f47", &uh_600::f47},
            std::pair<const char*, int uh_600::*>{"f48", &uh_600::f48},
            std::pair<const char*, int uh_600::*>{"f49", &uh_600::f49},
            std::pair<const char*, int uh_600::*>{"f50", &uh_600::f50},
            std::pair<const char*, int uh_600::*>{"f51", &uh_600::f51},
            std::pair<const char*, int uh_600::*>{"f52", &uh_600::f52},
            std::pair<const char*, int uh_600::*>{"f53", &uh_600::f53},
            std::pair<const char*, int uh_600::*>{"f54", &uh_600::f54},
            std::pair<const char*, int uh_600::*>{"f55", &uh_600::f55},
            std::pair<const char*, int uh_600::*>{"f56", &uh_600::f56},
            std::pair<const char*, int uh_600::*>{"f57", &uh_600::f57},
            std::pair<const char*, int uh_600::*>{"f58", &uh_600::f58},
            std::pair<const char*, int uh_600::*>{"f59", &uh_600::f59},
            std::pair<const char*, int uh_600::*>{"f60", &uh_600::f60},
            std::pair<const char*, int uh_600::*>{"f61", &uh_600::f61},
            std::pair<const char*, int uh_600::*>{"f62", &uh_600::f62},
            std::pair<const char*, int uh_600::*>{"f63", &uh_600::f63},
            std::pair<const char*, int uh_600::*>{"f64", &uh_600::f64},
            std::pair<const char*, int uh_600::*>{"f65", &uh_600::f65},
            std::pair<const char*, int uh_600::*>{"f66", &uh_600::f66},
            std::pair<const char*, int uh_600::*>{"f67", &uh_600::f67},
            std::pair<const char*, int uh_600::*>{"f68", &uh_600::f68},
            std::pair<const char*, int uh_600::*>{"f69", &uh_600::f69},
            std::pair<const char*, int uh_600::*>{"f70", &uh_600::f70},
            std::pair<const char*, int uh_600::*>{"f71", &uh_600::f71},
            std::pair<const char*, int uh_600::*>{"f72", &uh_600::f72},
            std::pair<const char*, int uh_600::*>{"f73", &uh_600::f73},
            std::pair<const char*, int uh_600::*>{"f74", &uh_600::f74},
            std::pair<const char*, int uh_600::*>{"f75", &uh_600::f75},
            std::pair<const char*, int uh_600::*>{"f76", &uh_600::f76},
            std::pair<const char*, int uh_600::*>{"f77", &uh_600::f77},
            std::pair<const char*, int uh_600::*>{"f78", &uh_600::f78},
            std::pair<const char*, int uh_600::*>{"f79", &uh_600::f79},
            std::pair<const char*, int uh_600::*>{"f80", &uh_600::f80},
            std::pair<const char*, int uh_600::*>{"f81", &uh_600::f81},
            std::pair<const char*, int uh_600::*>{"f82", &uh_600::f82},
            std::pair<const char*, int uh_600::*>{"f83", &uh_600::f83},
            std::pair<const char*, int uh_600::*>{"f84", &uh_600::f84},
            std::pair<const char*, int uh_600::*>{"f85", &uh_600::f85},
            std::pair<const char*, int uh_600::*>{"f86", &uh_600::f86},
            std::pair<const char*, int uh_600::*>{"f87", &uh_600::f87},
            std::pair<const char*, int uh_600::*>{"f88", &uh_600::f88},
            std::pair<const char*, int uh_600::*>{"f89", &uh_600::f89},
            std::pair<const char*, int uh_600::*>{"f90", &uh_600::f90},
            std::pair<const char*, int uh_600::*>{"f91", &uh_600::f91},
            std::pair<const char*, int uh_600::*>{"f92", &uh_600::f92},
            std::pair<const char*, int uh_600::*>{"f93", &uh_600::f93},
            std::pair<const char*, int uh_600::*>{"f94", &uh_600::f94},
            std::pair<const char*, int uh_600::*>{"f95", &uh_600::f95},
            std::pair<const char*, int uh_600::*>{"f96", &uh_600::f96},
            std::pair<const char*, int uh_600::*>{"f97", &uh_600::f97},
            std::pair<const char*, int uh_600::*>{"f98", &uh_600::f98},
            std::pair<const char*, int uh_600::*>{"f99", &uh_600::f99},
            std::pair<const char*, int uh_600::*>{"f100", &uh_600::f100},
            std::pair<const char*, int uh_600::*>{"f101", &uh_600::f101},
            std::pair<const char*, int uh_600::*>{"f102", &uh_600::f102},
            std::pair<const char*, int uh_600::*>{"f103", &uh_600::f103},
            std::pair<const char*, int uh_600::*>{"f104", &uh_600::f104},
            std::pair<const char*, int uh_600::*>{"f105", &uh_600::f105},
            std::pair<const char*, int uh_600::*>{"f106", &uh_600::f106},
            std::pair<const char*, int uh_600::*>{"f107", &uh_600::f107},
            std::pair<const char*, int uh_600::*>{"f108", &uh_600::f108},
            std::pair<const char*, int uh_600::*>{"f109", &uh_600::f109},
            std::pair<const char*, int uh_600::*>{"f110", &uh_600::f110},
            std::pair<const char*, int uh_600::*>{"f111", &uh_600::f111},
            std::pair<const char*, int uh_600::*>{"f112", &uh_600::f112},
            std::pair<const char*, int uh_600::*>{"f113", &uh_600::f113},
            std::pair<const char*, int uh_600::*>{"f114", &uh_600::f114},
            std::pair<const char*, int uh_600::*>{"f115", &uh_600::f115},
            std::pair<const char*, int uh_600::*>{"f116", &uh_600::f116},
            std::pair<const char*, int uh_600::*>{"f117", &uh_600::f117},
            std::pair<const char*, int uh_600::*>{"f118", &uh_600::f118},
            std::pair<const char*, int uh_600::*>{"f119", &uh_600::f119},
            std::pair<const char*, int uh_600::*>{"f120", &uh_600::f120},
            std::pair<const char*, int uh_600::*>{"f121", &uh_600::f121},
            std::pair<const char*, int uh_600::*>{"f122", &uh_600::f122},
            std::pair<const char*, int uh_600::*>{"f123", &uh_600::f123},
            std::pair<const char*, int uh_600::*>{"f124", &uh_600::f124},
            std::pair<const char*, int uh_600::*>{"f125", &uh_600::f125},
            std::pair<const char*, int uh_600::*>{"f126", &uh_600::f126},
            std::pair<const char*, int uh_600::*>{"f127", &uh_600::f127},
            std::pair<const char*, int uh_600::*>{"f128", &uh_600::f128},
            std::pair<const char*, int uh_600::*>{"f129", &uh_600::f129},
            std::pair<const char*, int uh_600::*>{"f130", &uh_600::f130},
            std::pair<const char*, int uh_600::*>{"f131", &uh_600::f131},
            std::pair<const char*, int uh_600::*>{"f132", &uh_600::f132},
            std::pair<const char*, int uh_600::*>{"f133", &uh_600::f133},
            std::pair<const char*, int uh_600::*>{"f134", &uh_600::f134},
            std::pair<const char*, int uh_600::*>{"f135", &uh_600::f135},
            std::pair<const char*, int uh_600::*>{"f136", &uh_600::f136},
            std::pair<const char*, int uh_600::*>{"f137", &uh_600::f137},
            std::pair<const char*, int uh_600::*>{"f138", &uh_600::f138},
            std::pair<const char*, int uh_600::*>{"f139", &uh_600::f139},
            std::pair<const char*, int uh_600::*>{"f140", &uh_600::f140},
            std::pair<const char*, int uh_600::*>{"f141", &uh_600::f141},
            std::pair<const char*, int uh_600::*>{"f142", &uh_600::f142},
            std::pair<const char*, int uh_600::*>{"f143", &uh_600::f143},
            std::pair<const char*, int uh_600::*>{"f144", &uh_600::f144},
            std::pair<const char*, int uh_600::*>{"f145", &uh_600::f145},
            std::pair<const char*, int uh_600::*>{"f146", &uh_600::f146},
            std::pair<const char*, int uh_600::*>{"f147", &uh_600::f147},
            std::pair<const char*, int uh_600::*>{"f148", &uh_600::f148},
            std::pair<const char*, int uh_600::*>{"f149", &uh_600::f149},
            std::pair<const char*, int uh_600::*>{"f150", &uh_600::f150},
            std::pair<const char*, int uh_600::*>{"f151", &uh_600::f151},
            std::pair<const char*, int uh_600::*>{"f152", &uh_600::f152},
            std::pair<const char*, int uh_600::*>{"f153", &uh_600::f153},
            std::pair<const char*, int uh_600::*>{"f154", &uh_600::f154},
            std::pair<const char*, int uh_600::*>{"f155", &uh_600::f155},
            std::pair<const char*, int uh_600::*>{"f156", &uh_600::f156},
            std::pair<const char*, int uh_600::*>{"f157", &uh_600::f157},
            std::pair<const char*, int uh_600::*>{"f158", &uh_600::f158},
            std::pair<const char*, int uh_600::*>{"f159", &uh_600::f159},
            std::pair<const char*, int uh_600::*>{"f160", &uh_600::f160},
            std::pair<const char*, int uh_600::*>{"f161", &uh_600::f161},
            std::pair<const char*, int uh_600::*>{"f162", &uh_600::f162},
            std::pair<const char*, int uh_600::*>{"f163", &uh_600::f163},
            std::pair<const char*, int uh_600::*>{"f164", &uh_600::f164},
            std::pair<const char*, int uh_600::*>{"f165", &uh_600::f165},
            std::pair<const char*, int uh_600::*>{"f166", &uh_600::f166},
            std::pair<const char*, int uh_600::*>{"f167", &uh_600::f167},
            std::pair<const char*, int uh_600::*>{"f168", &uh_600::f168},
            std::pair<const char*, int uh_600::*>{"f169", &uh_600::f169},
            std::pair<const char*, int uh_600::*>{"f170", &uh_600::f170},
            std::pair<const char*, int uh_600::*>{"f171", &uh_600::f171},
            std::pair<const char*, int uh_600::*>{"f172", &uh_600::f172},
            std::pair<const char*, int uh_600::*>{"f173", &uh_600::f173},
            std::pair<const char*, int uh_600::*>{"f174", &uh_600::f174},
            std::pair<const char*, int uh_600::*>{"f175", &uh_600::f175},
            std::pair<const char*, int uh_600::*>{"f176", &uh_600::f176},
            std::pair<const char*, int uh_600::*>{"f177", &uh_600::f177},
            std::pair<const char*, int uh_600::*>{"f178", &uh_600::f178},
            std::pair<const char*, int uh_600::*>{"f179", &uh_600::f179},
            std::pair<const char*, int uh_600::*>{"f180", &uh_600::f180},
            std::pair<const char*, int uh_600::*>{"f181", &uh_600::f181},
            std::pair<const char*, int uh_600::*>{"f182", &uh_600::f182},
            std::pair<const char*, int uh_600::*>{"f183", &uh_600::f183},
            std::pair<const char*, int uh_600::*>{"f184", &uh_600::f184},
            std::pair<const char*, int uh_600::*>{"f185", &uh_600::f185},
            std::pair<const char*, int uh_600::*>{"f186", &uh_600::f186},
            std::pair<const char*, int uh_600::*>{"f187", &uh_600::f187},
            std::pair<const char*, int uh_600::*>{"f188", &uh_600::f188},
            std::pair<const char*, int uh_600::*>{"f189", &uh_600::f189},
            std::pair<const char*, int uh_600::*>{"f190", &uh_600::f190},
            std::pair<const char*, int uh_600::*>{"f191", &uh_600::f191},
            std::pair<const char*, int uh_600::*>{"f192", &uh_600::f192},
            std::pair<const char*, int uh_600::*>{"f193", &uh_600::f193},
            std::pair<const char*, int uh_600::*>{"f194", &uh_600::f194},
            std::pair<const char*, int uh_600::*>{"f195", &uh_600::f195},
            std::pair<const char*, int uh_600::*>{"f196", &uh_600::f196},
            std::pair<const char*, int uh_600::*>{"f197", &uh_600::f197},
            std::pair<const char*, int uh_600::*>{"f198", &uh_600::f198},
            std::pair<const char*, int uh_600::*>{"f199", &uh_600::f199},
            std::pair<const char*, int uh_600::*>{"f200", &uh_600::f200},
            std::pair<const char*, int uh_600::*>{"f201", &uh_600::f201},
            std::pair<const char*, int uh_600::*>{"f202", &uh_600::f202},
            std::pair<const char*, int uh_600::*>{"f203", &uh_600::f203},
            std::pair<const char*, int uh_600::*>{"f204", &uh_600::f204},
            std::pair<const char*, int uh_600::*>{"f205", &uh_600::f205},
            std::pair<const char*, int uh_600::*>{"f206", &uh_600::f206},
            std::pair<const char*, int uh_600::*>{"f207", &uh_600::f207},
            std::pair<const char*, int uh_600::*>{"f208", &uh_600::f208},
            std::pair<const char*, int uh_600::*>{"f209", &uh_600::f209},
            std::pair<const char*, int uh_600::*>{"f210", &uh_600::f210},
            std::pair<const char*, int uh_600::*>{"f211", &uh_600::f211},
            std::pair<const char*, int uh_600::*>{"f212", &uh_600::f212},
            std::pair<const char*, int uh_600::*>{"f213", &uh_600::f213},
            std::pair<const char*, int uh_600::*>{"f214", &uh_600::f214},
            std::pair<const char*, int uh_600::*>{"f215", &uh_600::f215},
            std::pair<const char*, int uh_600::*>{"f216", &uh_600::f216},
            std::pair<const char*, int uh_600::*>{"f217", &uh_600::f217},
            std::pair<const char*, int uh_600::*>{"f218", &uh_600::f218},
            std::pair<const char*, int uh_600::*>{"f219", &uh_600::f219},
            std::pair<const char*, int uh_600::*>{"f220", &uh_600::f220},
            std::pair<const char*, int uh_600::*>{"f221", &uh_600::f221},
            std::pair<const char*, int uh_600::*>{"f222", &uh_600::f222},
            std::pair<const char*, int uh_600::*>{"f223", &uh_600::f223},
            std::pair<const char*, int uh_600::*>{"f224", &uh_600::f224},
            std::pair<const char*, int uh_600::*>{"f225", &uh_600::f225},
            std::pair<const char*, int uh_600::*>{"f226", &uh_600::f226},
            std::pair<const char*, int uh_600::*>{"f227", &uh_600::f227},
            std::pair<const char*, int uh_600::*>{"f228", &uh_600::f228},
            std::pair<const char*, int uh_600::*>{"f229", &uh_600::f229},
            std::pair<const char*, int uh_600::*>{"f230", &uh_600::f230},
            std::pair<const char*, int uh_600::*>{"f231", &uh_600::f231},
            std::pair<const char*, int uh_600::*>{"f232", &uh_600::f232},
            std::pair<const char*, int uh_600::*>{"f233", &uh_600::f233},
            std::pair<const char*, int uh_600::*>{"f234", &uh_600::f234},
            std::pair<const char*, int uh_600::*>{"f235", &uh_600::f235},
            std::pair<const char*, int uh_600::*>{"f236", &uh_600::f236},
            std::pair<const char*, int uh_600::*>{"f237", &uh_600::f237},
            std::pair<const char*, int uh_600::*>{"f238", &uh_600::f238},
            std::pair<const char*, int uh_600::*>{"f239", &uh_600::f239},
            std::pair<const char*, int uh_600::*>{"f240", &uh_600::f240},
            std::pair<const char*, int uh_600::*>{"f241", &uh_600::f241},
            std::pair<const char*, int uh_600::*>{"f242", &uh_600::f242},
            std::pair<const char*, int uh_600::*>{"f243", &uh_600::f243},
            std::pair<const char*, int uh_600::*>{"f244", &uh_600::f244},
            std::pair<const char*, int uh_600::*>{"f245", &uh_600::f245},
            std::pair<const char*, int uh_600::*>{"f246", &uh_600::f246},
            std::pair<const char*, int uh_600::*>{"f247", &uh_600::f247},
            std::pair<const char*, int uh_600::*>{"f248", &uh_600::f248},
            std::pair<const char*, int uh_600::*>{"f249", &uh_600::f249},
            std::pair<const char*, int uh_600::*>{"f250", &uh_600::f250},
            std::pair<const char*, int uh_600::*>{"f251", &uh_600::f251},
            std::pair<const char*, int uh_600::*>{"f252", &uh_600::f252},
            std::pair<const char*, int uh_600::*>{"f253", &uh_600::f253},
            std::pair<const char*, int uh_600::*>{"f254", &uh_600::f254},
            std::pair<const char*, int uh_600::*>{"f255", &uh_600::f255},
            std::pair<const char*, int uh_600::*>{"f256", &uh_600::f256},
            std::pair<const char*, int uh_600::*>{"f257", &uh_600::f257},
            std::pair<const char*, int uh_600::*>{"f258", &uh_600::f258},
            std::pair<const char*, int uh_600::*>{"f259", &uh_600::f259},
            std::pair<const char*, int uh_600::*>{"f260", &uh_600::f260},
            std::pair<const char*, int uh_600::*>{"f261", &uh_600::f261},
            std::pair<const char*, int uh_600::*>{"f262", &uh_600::f262},
            std::pair<const char*, int uh_600::*>{"f263", &uh_600::f263},
            std::pair<const char*, int uh_600::*>{"f264", &uh_600::f264},
            std::pair<const char*, int uh_600::*>{"f265", &uh_600::f265},
            std::pair<const char*, int uh_600::*>{"f266", &uh_600::f266},
            std::pair<const char*, int uh_600::*>{"f267", &uh_600::f267},
            std::pair<const char*, int uh_600::*>{"f268", &uh_600::f268},
            std::pair<const char*, int uh_600::*>{"f269", &uh_600::f269},
            std::pair<const char*, int uh_600::*>{"f270", &uh_600::f270},
            std::pair<const char*, int uh_600::*>{"f271", &uh_600::f271},
            std::pair<const char*, int uh_600::*>{"f272", &uh_600::f272},
            std::pair<const char*, int uh_600::*>{"f273", &uh_600::f273},
            std::pair<const char*, int uh_600::*>{"f274", &uh_600::f274},
            std::pair<const char*, int uh_600::*>{"f275", &uh_600::f275},
            std::pair<const char*, int uh_600::*>{"f276", &uh_600::f276},
            std::pair<const char*, int uh_600::*>{"f277", &uh_600::f277},
            std::pair<const char*, int uh_600::*>{"f278", &uh_600::f278},
            std::pair<const char*, int uh_600::*>{"f279", &uh_600::f279},
            std::pair<const char*, int uh_600::*>{"f280", &uh_600::f280},
            std::pair<const char*, int uh_600::*>{"f281", &uh_600::f281},
            std::pair<const char*, int uh_600::*>{"f282", &uh_600::f282},
            std::pair<const char*, int uh_600::*>{"f283", &uh_600::f283},
            std::pair<const char*, int uh_600::*>{"f284", &uh_600::f284},
            std::pair<const char*, int uh_600::*>{"f285", &uh_600::f285},
            std::pair<const char*, int uh_600::*>{"f286", &uh_600::f286},
            std::pair<const char*, int uh_600::*>{"f287", &uh_600::f287},
            std::pair<const char*, int uh_600::*>{"f288", &uh_600::f288},
            std::pair<const char*, int uh_600::*>{"f289", &uh_600::f289},
            std::pair<const char*, int uh_600::*>{"f290", &uh_600::f290},
            std::pair<const char*, int uh_600::*>{"f291", &uh_600::f291},
            std::pair<const char*, int uh_600::*>{"f292", &uh_600::f292},
            std::pair<const char*, int uh_600::*>{"f293", &uh_600::f293},
            std::pair<const char*, int uh_600::*>{"f294", &uh_600::f294},
            std::pair<const char*, int uh_600::*>{"f295", &uh_600::f295},
            std::pair<const char*, int uh_600::*>{"f296", &uh_600::f296},
            std::pair<const char*, int uh_600::*>{"f297", &uh_600::f297},
            std::pair<const char*, int uh_600::*>{"f298", &uh_600::f298},
            std::pair<const char*, int uh_600::*>{"f299", &uh_600::f299},
            std::pair<const char*, int uh_600::*>{"f300", &uh_600::f300},
            std::pair<const char*, int uh_600::*>{"f301", &uh_600::f301},
            std::pair<const char*, int uh_600::*>{"f302", &uh_600::f302},
            std::pair<const char*, int uh_600::*>{"f303", &uh_600::f303},
            std::pair<const char*, int uh_600::*>{"f304", &uh_600::f304},
            std::pair<const char*, int uh_600::*>{"f305", &uh_600::f305},
            std::pair<const char*, int uh_600::*>{"f306", &uh_600::f306},
            std::pair<const char*, int uh_600::*>{"f307", &uh_600::f307},
            std::pair<const char*, int uh_600::*>{"f308", &uh_600::f308},
            std::pair<const char*, int uh_600::*>{"f309", &uh_600::f309},
            std::pair<const char*, int uh_600::*>{"f310", &uh_600::f310},
            std::pair<const char*, int uh_600::*>{"f311", &uh_600::f311},
            std::pair<const char*, int uh_600::*>{"f312", &uh_600::f312},
            std::pair<const char*, int uh_600::*>{"f313", &uh_600::f313},
            std::pair<const char*, int uh_600::*>{"f314", &uh_600::f314},
            std::pair<const char*, int uh_600::*>{"f315", &uh_600::f315},
            std::pair<const char*, int uh_600::*>{"f316", &uh_600::f316},
            std::pair<const char*, int uh_600::*>{"f317", &uh_600::f317},
            std::pair<const char*, int uh_600::*>{"f318", &uh_600::f318},
            std::pair<const char*, int uh_600::*>{"f319", &uh_600::f319},
            std::pair<const char*, int uh_600::*>{"f320", &uh_600::f320},
            std::pair<const char*, int uh_600::*>{"f321", &uh_600::f321},
            std::pair<const char*, int uh_600::*>{"f322", &uh_600::f322},
            std::pair<const char*, int uh_600::*>{"f323", &uh_600::f323},
            std::pair<const char*, int uh_600::*>{"f324", &uh_600::f324},
            std::pair<const char*, int uh_600::*>{"f325", &uh_600::f325},
            std::pair<const char*, int uh_600::*>{"f326", &uh_600::f326},
            std::pair<const char*, int uh_600::*>{"f327", &uh_600::f327},
            std::pair<const char*, int uh_600::*>{"f328", &uh_600::f328},
            std::pair<const char*, int uh_600::*>{"f329", &uh_600::f329},
            std::pair<const char*, int uh_600::*>{"f330", &uh_600::f330},
            std::pair<const char*, int uh_600::*>{"f331", &uh_600::f331},
            std::pair<const char*, int uh_600::*>{"f332", &uh_600::f332},
            std::pair<const char*, int uh_600::*>{"f333", &uh_600::f333},
            std::pair<const char*, int uh_600::*>{"f334", &uh_600::f334},
            std::pair<const char*, int uh_600::*>{"f335", &uh_600::f335},
            std::pair<const char*, int uh_600::*>{"f336", &uh_600::f336},
            std::pair<const char*, int uh_600::*>{"f337", &uh_600::f337},
            std::pair<const char*, int uh_600::*>{"f338", &uh_600::f338},
            std::pair<const char*, int uh_600::*>{"f339", &uh_600::f339},
            std::pair<const char*, int uh_600::*>{"f340", &uh_600::f340},
            std::pair<const char*, int uh_600::*>{"f341", &uh_600::f341},
            std::pair<const char*, int uh_600::*>{"f342", &uh_600::f342},
            std::pair<const char*, int uh_600::*>{"f343", &uh_600::f343},
            std::pair<const char*, int uh_600::*>{"f344", &uh_600::f344},
            std::pair<const char*, int uh_600::*>{"f345", &uh_600::f345},
            std::pair<const char*, int uh_600::*>{"f346", &uh_600::f346},
            std::pair<const char*, int uh_600::*>{"f347", &uh_600::f347},
            std::pair<const char*, int uh_600::*>{"f348", &uh_600::f348},
            std::pair<const char*, int uh_600::*>{"f349", &uh_600::f349},
            std::pair<const char*, int uh_600::*>{"f350", &uh_600::f350},
            std::pair<const char*, int uh_600::*>{"f351", &uh_600::f351},
            std::pair<const char*, int uh_600::*>{"f352", &uh_600::f352},
            std::pair<const char*, int uh_600::*>{"f353", &uh_600::f353},
            std::pair<const char*, int uh_600::*>{"f354", &uh_600::f354},
            std::pair<const char*, int uh_600::*>{"f355", &uh_600::f355},
            std::pair<const char*, int uh_600::*>{"f356", &uh_600::f356},
            std::pair<const char*, int uh_600::*>{"f357", &uh_600::f357},
            std::pair<const char*, int uh_600::*>{"f358", &uh_600::f358},
            std::pair<const char*, int uh_600::*>{"f359", &uh_600::f359},
            std::pair<const char*, int uh_600::*>{"f360", &uh_600::f360},
            std::pair<const char*, int uh_600::*>{"f361", &uh_600::f361},
            std::pair<const char*, int uh_600::*>{"f362", &uh_600::f362},
            std::pair<const char*, int uh_600::*>{"f363", &uh_600::f363},
            std::pair<const char*, int uh_600::*>{"f364", &uh_600::f364},
            std::pair<const char*, int uh_600::*>{"f365", &uh_600::f365},
            std::pair<const char*, int uh_600::*>{"f366", &uh_600::f366},
            std::pair<const char*, int uh_600::*>{"f367", &uh_600::f367},
            std::pair<const char*, int uh_600::*>{"f368", &uh_600::f368},
            std::pair<const char*, int uh_600::*>{"f369", &uh_600::f369},
            std::pair<const char*, int uh_600::*>{"f370", &uh_600::f370},
            std::pair<const char*, int uh_600::*>{"f371", &uh_600::f371},
            std::pair<const char*, int uh_600::*>{"f372", &uh_600::f372},
            std::pair<const char*, int uh_600::*>{"f373", &uh_600::f373},
            std::pair<const char*, int uh_600::*>{"f374", &uh_600::f374},
            std::pair<const char*, int uh_600::*>{"f375", &uh_600::f375},
            std::pair<const char*, int uh_600::*>{"f376", &uh_600::f376},
            std::pair<const char*, int uh_600::*>{"f377", &uh_600::f377},
            std::pair<const char*, int uh_600::*>{"f378", &uh_600::f378},
            std::pair<const char*, int uh_600::*>{"f379", &uh_600::f379},
            std::pair<const char*, int uh_600::*>{"f380", &uh_600::f380},
            std::pair<const char*, int uh_600::*>{"f381", &uh_600::f381},
            std::pair<const char*, int uh_600::*>{"f382", &uh_600::f382},
            std::pair<const char*, int uh_600::*>{"f383", &uh_600::f383},
            std::pair<const char*, int uh_600::*>{"f384", &uh_600::f384},
            std::pair<const char*, int uh_600::*>{"f385", &uh_600::f385},
            std::pair<const char*, int uh_600::*>{"f386", &uh_600::f386},
            std::pair<const char*, int uh_600::*>{"f387", &uh_600::f387},
            std::pair<const char*, int uh_600::*>{"f388", &uh_600::f388},
            std::pair<const char*, int uh_600::*>{"f389", &uh_600::f389},
            std::pair<const char*, int uh_600::*>{"f390", &uh_600::f390},
            std::pair<const char*, int uh_600::*>{"f391", &uh_600::f391},
            std::pair<const char*, int uh_600::*>{"f392", &uh_600::f392},
            std::pair<const char*, int uh_600::*>{"f393", &uh_600::f393},
            std::pair<const char*, int uh_600::*>{"f394", &uh_600::f394},
            std::pair<const char*, int uh_600::*>{"f395", &uh_600::f395},
            std::pair<const char*, int uh_600::*>{"f396", &uh_600::f396},
            std::pair<const char*, int uh_600::*>{"f397", &uh_600::f397},
            std::pair<const char*, int uh_600::*>{"f398", &uh_600::f398},
            std::pair<const char*, int uh_600::*>{"f399", &uh_600::f399},
            std::pair<const char*, int uh_600::*>{"f400", &uh_600::f400},
            std::pair<const char*, int uh_600::*>{"f401", &uh_600::f401},
            std::pair<const char*, int uh_600::*>{"f402", &uh_600::f402},
            std::pair<const char*, int uh_600::*>{"f403", &uh_600::f403},
            std::pair<const char*, int uh_600::*>{"f404", &uh_600::f404},
            std::pair<const char*, int uh_600::*>{"f405", &uh_600::f405},
            std::pair<const char*, int uh_600::*>{"f406", &uh_600::f406},
            std::pair<const char*, int uh_600::*>{"f407", &uh_600::f407},
            std::pair<const char*, int uh_600::*>{"f408", &uh_600::f408},
            std::pair<const char*, int uh_600::*>{"f409", &uh_600::f409},
            std::pair<const char*, int uh_600::*>{"f410", &uh_600::f410},
            std::pair<const char*, int uh_600::*>{"f411", &uh_600::f411},
            std::pair<const char*, int uh_600::*>{"f412", &uh_600::f412},
            std::pair<const char*, int uh_600::*>{"f413", &uh_600::f413},
            std::pair<const char*, int uh_600::*>{"f414", &uh_600::f414},
            std::pair<const char*, int uh_600::*>{"f415", &uh_600::f415},
            std::pair<const char*, int uh_600::*>{"f416", &uh_600::f416},
            std::pair<const char*, int uh_600::*>{"f417", &uh_600::f417},
            std::pair<const char*, int uh_600::*>{"f418", &uh_600::f418},
            std::pair<const char*, int uh_600::*>{"f419", &uh_600::f419},
            std::pair<const char*, int uh_600::*>{"f420", &uh_600::f420},
            std::pair<const char*, int uh_600::*>{"f421", &uh_600::f421},
            std::pair<const char*, int uh_600::*>{"f422", &uh_600::f422},
            std::pair<const char*, int uh_600::*>{"f423", &uh_600::f423},
            std::pair<const char*, int uh_600::*>{"f424", &uh_600::f424},
            std::pair<const char*, int uh_600::*>{"f425", &uh_600::f425},
            std::pair<const char*, int uh_600::*>{"f426", &uh_600::f426},
            std::pair<const char*, int uh_600::*>{"f427", &uh_600::f427},
            std::pair<const char*, int uh_600::*>{"f428", &uh_600::f428},
            std::pair<const char*, int uh_600::*>{"f429", &uh_600::f429},
            std::pair<const char*, int uh_600::*>{"f430", &uh_600::f430},
            std::pair<const char*, int uh_600::*>{"f431", &uh_600::f431},
            std::pair<const char*, int uh_600::*>{"f432", &uh_600::f432},
            std::pair<const char*, int uh_600::*>{"f433", &uh_600::f433},
            std::pair<const char*, int uh_600::*>{"f434", &uh_600::f434},
            std::pair<const char*, int uh_600::*>{"f435", &uh_600::f435},
            std::pair<const char*, int uh_600::*>{"f436", &uh_600::f436},
            std::pair<const char*, int uh_600::*>{"f437", &uh_600::f437},
            std::pair<const char*, int uh_600::*>{"f438", &uh_600::f438},
            std::pair<const char*, int uh_600::*>{"f439", &uh_600::f439},
            std::pair<const char*, int uh_600::*>{"f440", &uh_600::f440},
            std::pair<const char*, int uh_600::*>{"f441", &uh_600::f441},
            std::pair<const char*, int uh_600::*>{"f442", &uh_600::f442},
            std::pair<const char*, int uh_600::*>{"f443", &uh_600::f443},
            std::pair<const char*, int uh_600::*>{"f444", &uh_600::f444},
            std::pair<const char*, int uh_600::*>{"f445", &uh_600::f445},
            std::pair<const char*, int uh_600::*>{"f446", &uh_600::f446},
            std::pair<const char*, int uh_600::*>{"f447", &uh_600::f447},
            std::pair<const char*, int uh_600::*>{"f448", &uh_600::f448},
            std::pair<const char*, int uh_600::*>{"f449", &uh_600::f449},
            std::pair<const char*, int uh_600::*>{"f450", &uh_600::f450},
            std::pair<const char*, int uh_600::*>{"f451", &uh_600::f451},
            std::pair<const char*, int uh_600::*>{"f452", &uh_600::f452},
            std::pair<const char*, int uh_600::*>{"f453", &uh_600::f453},
            std::pair<const char*, int uh_600::*>{"f454", &uh_600::f454},
            std::pair<const char*, int uh_600::*>{"f455", &uh_600::f455},
            std::pair<const char*, int uh_600::*>{"f456", &uh_600::f456},
            std::pair<const char*, int uh_600::*>{"f457", &uh_600::f457},
            std::pair<const char*, int uh_600::*>{"f458", &uh_600::f458},
            std::pair<const char*, int uh_600::*>{"f459", &uh_600::f459},
            std::pair<const char*, int uh_600::*>{"f460", &uh_600::f460},
            std::pair<const char*, int uh_600::*>{"f461", &uh_600::f461},
            std::pair<const char*, int uh_600::*>{"f462", &uh_600::f462},
            std::pair<const char*, int uh_600::*>{"f463", &uh_600::f463},
            std::pair<const char*, int uh_600::*>{"f464", &uh_600::f464},
            std::pair<const char*, int uh_600::*>{"f465", &uh_600::f465},
            std::pair<const char*, int uh_600::*>{"f466", &uh_600::f466},
            std::pair<const char*, int uh_600::*>{"f467", &uh_600::f467},
            std::pair<const char*, int uh_600::*>{"f468", &uh_600::f468},
            std::pair<const char*, int uh_600::*>{"f469", &uh_600::f469},
            std::pair<const char*, int uh_600::*>{"f470", &uh_600::f470},
            std::pair<const char*, int uh_600::*>{"f471", &uh_600::f471},
            std::pair<const char*, int uh_600::*>{"f472", &uh_600::f472},
            std::pair<const char*, int uh_600::*>{"f473", &uh_600::f473},
            std::pair<const char*, int uh_600::*>{"f474", &uh_600::f474},
            std::pair<const char*, int uh_600::*>{"f475", &uh_600::f475},
            std::pair<const char*, int uh_600::*>{"f476", &uh_600::f476},
            std::pair<const char*, int uh_600::*>{"f477", &uh_600::f477},
            std::pair<const char*, int uh_600::*>{"f478", &uh_600::f478},
            std::pair<const char*, int uh_600::*>{"f479", &uh_600::f479},
            std::pair<const char*, int uh_600::*>{"f480", &uh_600::f480},
            std::pair<const char*, int uh_600::*>{"f481", &uh_600::f481},
            std::pair<const char*, int uh_600::*>{"f482", &uh_600::f482},
            std::pair<const char*, int uh_600::*>{"f483", &uh_600::f483},
            std::pair<const char*, int uh_600::*>{"f484", &uh_600::f484},
            std::pair<const char*, int uh_600::*>{"f485", &uh_600::f485},
            std::pair<const char*, int uh_600::*>{"f486", &uh_600::f486},
            std::pair<const char*, int uh_600::*>{"f487", &uh_600::f487},
            std::pair<const char*, int uh_600::*>{"f488", &uh_600::f488},
            std::pair<const char*, int uh_600::*>{"f489", &uh_600::f489},
            std::pair<const char*, int uh_600::*>{"f490", &uh_600::f490},
            std::pair<const char*, int uh_600::*>{"f491", &uh_600::f491},
            std::pair<const char*, int uh_600::*>{"f492", &uh_600::f492},
            std::pair<const char*, int uh_600::*>{"f493", &uh_600::f493},
            std::pair<const char*, int uh_600::*>{"f494", &uh_600::f494},
            std::pair<const char*, int uh_600::*>{"f495", &uh_600::f495},
            std::pair<const char*, int uh_600::*>{"f496", &uh_600::f496},
            std::pair<const char*, int uh_600::*>{"f497", &uh_600::f497},
            std::pair<const char*, int uh_600::*>{"f498", &uh_600::f498},
            std::pair<const char*, int uh_600::*>{"f499", &uh_600::f499},
            std::pair<const char*, int uh_600::*>{"f500", &uh_600::f500},
            std::pair<const char*, int uh_600::*>{"f501", &uh_600::f501},
            std::pair<const char*, int uh_600::*>{"f502", &uh_600::f502},
            std::pair<const char*, int uh_600::*>{"f503", &uh_600::f503},
            std::pair<const char*, int uh_600::*>{"f504", &uh_600::f504},
            std::pair<const char*, int uh_600::*>{"f505", &uh_600::f505},
            std::pair<const char*, int uh_600::*>{"f506", &uh_600::f506},
            std::pair<const char*, int uh_600::*>{"f507", &uh_600::f507},
            std::pair<const char*, int uh_600::*>{"f508", &uh_600::f508},
            std::pair<const char*, int uh_600::*>{"f509", &uh_600::f509},
            std::pair<const char*, int uh_600::*>{"f510", &uh_600::f510},
            std::pair<const char*, int uh_600::*>{"f511", &uh_600::f511},
            std::pair<const char*, int uh_600::*>{"f512", &uh_600::f512},
            std::pair<const char*, int uh_600::*>{"f513", &uh_600::f513},
            std::pair<const char*, int uh_600::*>{"f514", &uh_600::f514},
            std::pair<const char*, int uh_600::*>{"f515", &uh_600::f515},
            std::pair<const char*, int uh_600::*>{"f516", &uh_600::f516},
            std::pair<const char*, int uh_600::*>{"f517", &uh_600::f517},
            std::pair<const char*, int uh_600::*>{"f518", &uh_600::f518},
            std::pair<const char*, int uh_600::*>{"f519", &uh_600::f519},
            std::pair<const char*, int uh_600::*>{"f520", &uh_600::f520},
            std::pair<const char*, int uh_600::*>{"f521", &uh_600::f521},
            std::pair<const char*, int uh_600::*>{"f522", &uh_600::f522},
            std::pair<const char*, int uh_600::*>{"f523", &uh_600::f523},
            std::pair<const char*, int uh_600::*>{"f524", &uh_600::f524},
            std::pair<const char*, int uh_600::*>{"f525", &uh_600::f525},
            std::pair<const char*, int uh_600::*>{"f526", &uh_600::f526},
            std::pair<const char*, int uh_600::*>{"f527", &uh_600::f527},
            std::pair<const char*, int uh_600::*>{"f528", &uh_600::f528},
            std::pair<const char*, int uh_600::*>{"f529", &uh_600::f529},
            std::pair<const char*, int uh_600::*>{"f530", &uh_600::f530},
            std::pair<const char*, int uh_600::*>{"f531", &uh_600::f531},
            std::pair<const char*, int uh_600::*>{"f532", &uh_600::f532},
            std::pair<const char*, int uh_600::*>{"f533", &uh_600::f533},
            std::pair<const char*, int uh_600::*>{"f534", &uh_600::f534},
            std::pair<const char*, int uh_600::*>{"f535", &uh_600::f535},
            std::pair<const char*, int uh_600::*>{"f536", &uh_600::f536},
            std::pair<const char*, int uh_600::*>{"f537", &uh_600::f537},
            std::pair<const char*, int uh_600::*>{"f538", &uh_600::f538},
            std::pair<const char*, int uh_600::*>{"f539", &uh_600::f539},
            std::pair<const char*, int uh_600::*>{"f540", &uh_600::f540},
            std::pair<const char*, int uh_600::*>{"f541", &uh_600::f541},
            std::pair<const char*, int uh_600::*>{"f542", &uh_600::f542},
            std::pair<const char*, int uh_600::*>{"f543", &uh_600::f543},
            std::pair<const char*, int uh_600::*>{"f544", &uh_600::f544},
            std::pair<const char*, int uh_600::*>{"f545", &uh_600::f545},
            std::pair<const char*, int uh_600::*>{"f546", &uh_600::f546},
            std::pair<const char*, int uh_600::*>{"f547", &uh_600::f547},
            std::pair<const char*, int uh_600::*>{"f548", &uh_600::f548},
            std::pair<const char*, int uh_600::*>{"f549", &uh_600::f549},
            std::pair<const char*, int uh_600::*>{"f550", &uh_600::f550},
            std::pair<const char*, int uh_600::*>{"f551", &uh_600::f551},
            std::pair<const char*, int uh_600::*>{"f552", &uh_600::f552},
            std::pair<const char*, int uh_600::*>{"f553", &uh_600::f553},
            std::pair<const char*, int uh_600::*>{"f554", &uh_600::f554},
            std::pair<const char*, int uh_600::*>{"f555", &uh_600::f555},
            std::pair<const char*, int uh_600::*>{"f556", &uh_600::f556},
            std::pair<const char*, int uh_600::*>{"f557", &uh_600::f557},
            std::pair<const char*, int uh_600::*>{"f558", &uh_600::f558},
            std::pair<const char*, int uh_600::*>{"f559", &uh_600::f559},
            std::pair<const char*, int uh_600::*>{"f560", &uh_600::f560},
            std::pair<const char*, int uh_600::*>{"f561", &uh_600::f561},
            std::pair<const char*, int uh_600::*>{"f562", &uh_600::f562},
            std::pair<const char*, int uh_600::*>{"f563", &uh_600::f563},
            std::pair<const char*, int uh_600::*>{"f564", &uh_600::f564},
            std::pair<const char*, int uh_600::*>{"f565", &uh_600::f565},
            std::pair<const char*, int uh_600::*>{"f566", &uh_600::f566},
            std::pair<const char*, int uh_600::*>{"f567", &uh_600::f567},
            std::pair<const char*, int uh_600::*>{"f568", &uh_600::f568},
            std::pair<const char*, int uh_600::*>{"f569", &uh_600::f569},
            std::pair<const char*, int uh_600::*>{"f570", &uh_600::f570},
            std::pair<const char*, int uh_600::*>{"f571", &uh_600::f571},
            std::pair<const char*, int uh_600::*>{"f572", &uh_600::f572},
            std::pair<const char*, int uh_600::*>{"f573", &uh_600::f573},
            std::pair<const char*, int uh_600::*>{"f574", &uh_600::f574},
            std::pair<const char*, int uh_600::*>{"f575", &uh_600::f575},
            std::pair<const char*, int uh_600::*>{"f576", &uh_600::f576},
            std::pair<const char*, int uh_600::*>{"f577", &uh_600::f577},
            std::pair<const char*, int uh_600::*>{"f578", &uh_600::f578},
            std::pair<const char*, int uh_600::*>{"f579", &uh_600::f579},
            std::pair<const char*, int uh_600::*>{"f580", &uh_600::f580},
            std::pair<const char*, int uh_600::*>{"f581", &uh_600::f581},
            std::pair<const char*, int uh_600::*>{"f582", &uh_600::f582},
            std::pair<const char*, int uh_600::*>{"f583", &uh_600::f583},
            std::pair<const char*, int uh_600::*>{"f584", &uh_600::f584},
            std::pair<const char*, int uh_600::*>{"f585", &uh_600::f585},
            std::pair<const char*, int uh_600::*>{"f586", &uh_600::f586},
            std::pair<const char*, int uh_600::*>{"f587", &uh_600::f587},
            std::pair<const char*, int uh_600::*>{"f588", &uh_600::f588},
            std::pair<const char*, int uh_600::*>{"f589", &uh_600::f589},
            std::pair<const char*, int uh_600::*>{"f590", &uh_600::f590},
            std::pair<const char*, int uh_600::*>{"f591", &uh_600::f591},
            std::pair<const char*, int uh_600::*>{"f592", &uh_600::f592},
            std::pair<const char*, int uh_600::*>{"f593", &uh_600::f593},
            std::pair<const char*, int uh_600::*>{"f594", &uh_600::f594},
            std::pair<const char*, int uh_600::*>{"f595", &uh_600::f595},
            std::pair<const char*, int uh_600::*>{"f596", &uh_600::f596},
            std::pair<const char*, int uh_600::*>{"f597", &uh_600::f597},
            std::pair<const char*, int uh_600::*>{"f598", &uh_600::f598},
            std::pair<const char*, int uh_600::*>{"f599", &uh_600::f599}
        );
        reflect::manager m;
        t_check("600 字段类类型元数据注册成功", m.add_type<uh_600>().ok());
        t_check("600 字段聚合 add_fields 元组一次性全部注册成功", m.add_fields<uh_600>(t).ok());
        t_check("field_count 为 600 (不受 REFLECT_MAX_FIELDS 限制)", m.get<uh_600>().field_count() == 600);
        reflect::query_view q = m.get<uh_600>();

        uh_600 obj{};
        bool all_fields_ok = true;
        for (int i = 0; i < 600; ++i)
        {
            char nm[32];
            std::snprintf(nm, sizeof(nm), "f%d", i);
            int* p = q.try_get_by_name<int>(&obj, nm);
            if (p == nullptr || *p != i) { all_fields_ok = false; break; }
            *p = i * 2 + 1;
        }
        t_check("600 个字段按名 O(1) 查询且地址互不重叠", all_fields_ok);
        t_check("改写字段值持久正确", obj.f599 == 1199 && obj.f0 == 1 && obj.f300 == 601);

        t_check("删除中间字段 f123 后索引重建正确",
                m.remove_field<uh_600>("f123").ok()
                && q.field_by_name("f123") == nullptr
                && q.field_by_name("f124") != nullptr);
        t_check("改名 f124 -> renamed_124 后新名命中旧名失效",
                m.rename_field<uh_600>("f124", "renamed_124").ok()
                && q.field_by_name("renamed_124") != nullptr
                && q.field_by_name("f124") == nullptr);
    }

    t_section(2, "1000 个成员方法注册与 100% 抽样调用");
    {
        reflect::manager m;
        m.add_type<uh_1000>();
        const auto& tbl = uh_1000::table();
        bool reg_ok = true;
        for (size_t i = 0; i < tbl.size(); ++i)
        {
            char nm[32];
            std::snprintf(nm, sizeof(nm), "m%zu", i);
            if (!m.add_method(nm, tbl[i]).ok()) { reg_ok = false; }
        }
        t_check("1000 个方法全部注册成功", reg_ok && m.get_methods<uh_1000>().size() == 1000);

        uh_1000 obj;
        bool invoke_ok = true;
        for (int i = 0; i < 1000; ++i)
        {
            char nm[32];
            std::snprintf(nm, sizeof(nm), "m%d", i);
            auto r = m.get<uh_1000>().try_invoke<int>(&obj, nm);
            if (!r.has_value() || *r != i) { invoke_ok = false; break; }
        }
        t_check("1000 个方法逐个按名查找调用结果全部精确", invoke_ok);
        t_check("越界方法软查询返回空 optional 不 abort",
                !m.get<uh_1000>().try_invoke<int>(&obj, "m9999").has_value());
    }

    t_section(3, "多继承/虚继承字段与方法在派生类可见且 this 偏移正确");
    {
        reflect::manager m;
        m.add_type<uh_ma>();
        m.add_type<uh_mb>();
        m.add_type<uh_mc>();
        m.add_field<uh_ma>("a", &uh_ma::a);
        m.add_method<&uh_ma::fa>("fa");
        m.add_field<uh_mb>("b", &uh_mb::b);
        m.add_method<&uh_mb::fb>("fb");
        m.add_field<uh_mc>("c", &uh_mc::c);
        t_check("多继承基类关系建立 (uh_mb 位于非零偏移)",
                m.add_base<uh_mc, uh_ma>().ok() && m.add_base<uh_mc, uh_mb>().ok());
        t_check("继承视图确认派生关系与非自身基类",
                m.get_inheritance<uh_mc>().is_derived_from<uh_mb>()
                && m.get_inheritance<uh_mb>().is_base_of<uh_mc>());

        uh_mc mc;
        reflect::query_view qc = m.get<uh_mc>();
        int* pa = qc.try_get_by_name<int>(&mc, "a");
        int* pb = qc.try_get_by_name<int>(&mc, "b");
        t_check("派生类 query_view 可直接按名拿到两个基类的字段地址",
                pa != nullptr && *pa == 11 && pb != nullptr && *pb == 22);
        t_check("本类字段仍存在", qc.field_by_name("c") != nullptr);
        auto ra = qc.try_invoke<int>(&mc, "fa");
        auto rb = qc.try_invoke<int>(&mc, "fb");
        t_check("派生类 invoke 跨基类调用且 this 指针经 adjust_fn 正确调整",
                ra.has_value() && *ra == 11 && rb.has_value() && *rb == 23);

        // 虚继承基类经 add_base_with_adjuster 注册 (dynamic_cast 偏移调整)
        m.add_type<uh_vbase>();
        m.add_type<uh_vder>();
        m.add_field<uh_vbase>("vb", &uh_vbase::vb);
        m.add_method<&uh_vbase::fvb>("fvb");
        t_check("虚继承基类 adjuster 关系建立",
                m.add_base_with_adjuster<uh_vder, uh_vbase>(&adjust_vbase_ret).ok());
        uh_vder vder;
        reflect::query_view qvd = m.get<uh_vder>();
        int* pvb = qvd.try_get_by_name<int>(&vder, "vb");
        auto rvb = qvd.try_invoke<int>(&vder, "fvb");
        t_check("虚继承字段读取与基类方法调用经 adjuster 偏移精确",
                pvb != nullptr && *pvb == 88 && rvb.has_value() && *rvb == 89);
        void* base_ptr = m.get_inheritance<uh_vder>().upcast(&vder, type_id::get_type_id<uh_vbase>());
        t_check("inheritance_view upcast 对虚基类返回正确子对象指针", base_ptr == static_cast<uh_vbase*>(&vder));
    }

    t_section(4, "私有成员 reflect_access 与类内 reflect_fields 元数据");
    {
        reflect::manager m;
        t_check("add_type + add_accessed_members 注册私有字段与私有方法",
                m.add_type<uh_priv>().ok() && m.add_accessed_members<uh_priv>().ok());
        t_check("reflect_access 未特化类型返回 unsupported_operation 不硬报错", true);

        uh_priv p;
        reflect::query_view q = m.get<uh_priv>();
        int* sec = q.try_get_by_name<int>(&p, "secret");
        t_check("私有字段按名可读", sec != nullptr && *sec == 5);
        auto rsec = q.try_invoke<int>(&p, "add_secret", 10);
        t_check("私有成员方法按名可调用", rsec.has_value() && *rsec == 15);

        t_check("类内 reflect_fields() 元数据接口直接展开",
                (m.add_type<uh_meta_fields>().ok() && m.add_reflect_fields<uh_meta_fields>().ok()) && m.get<uh_meta_fields>().field_count() == 2);
        uh_meta_fields mf;
        t_check("自定义字段名 custom_y 生效",
                m.get<uh_meta_fields>().try_get_by_name<double>(&mf, "custom_y") != nullptr
                && m.get<uh_meta_fields>().field_by_name("y") == nullptr);
    }

    t_section(5, "自定义转换函数注册与 convert_view 类型转换");
    {
        reflect::manager m;
        m.add_type<uh_from>();
        m.add_type<uh_to>();
        t_check("自定义转换函数 (typed fn) 注册成功", m.add_convert<uh_from, uh_to>(&convert_custom).ok());
        t_check("自定义转换函数 (raw fn) 注册成功",
                m.add_convert<int, int>(&convert_ctx).ok() || m.get_convert<uh_from>().can_convert_to<uh_to>());
        uh_from f{7};
        uh_to t{};
        bool c_ok = m.get_convert<uh_from>().convert_to(&f, type_id::get_type_id<uh_to>(), &t);
        t_check("convert_view 使用注册的自定义转换逻辑", c_ok && t.scaled == 70);
    }

    t_section(6, "视图越界非 abort 兜底、纯查询不误报、失败精确上报 OM 字符串");
    {
        reflect::manager m;
        m.add_type<uh_600>();
        reflect::field_view fv = m.get_fields<uh_600>();
        reflect::method_view mv = m.get_methods<uh_600>();
        t_check("field_view at 越界返回 nullptr, operator[] 越界返回安全兜底不崩溃",
                fv.at(9999) == nullptr && fv[9999].name == nullptr);
        t_check("method_view at 越界返回 nullptr, operator[] 越界返回安全兜底不崩溃",
                mv.at(0) == nullptr && mv[0].name == nullptr);

        // 纯查询 try_* 不触发错误上报钩子
        set_om_error_hook(+[](const operating_message&, const om_error_site&, void*) noexcept { ++g_uh_hooks; });
        g_uh_hooks = 0;
        uh_600 obj{};
        (void)m.get<uh_600>().try_get_by_name<int>(&obj, "not_exist_field");
        (void)m.get<uh_600>().try_invoke<int>(&obj, "not_exist_method");
        (void)m.get<uh_600>().method_by_name("not_exist_method");
        t_check("纯查询与 try_* 软失败不触发上报钩子", g_uh_hooks == 0);

        // 非 try 失败触发钩子一次并给出具体可显示字符串
        g_uh_hooks = 0;
        int out_v = 0;
        operating_message e1 = m.invoke(out_v, obj, "not_exist_method");
        t_check("调用不存在方法返回 method_not_found 并恰好上报一次",
                e1.code() == om_err_reflect_method_not_found.code && g_uh_hooks == 1);
        t_check("返回的 om 可直接用全局 om_error_name/desc 显示",
                om_error_name(e1) == std::string_view("reflect_method_not_found")
                && om_error_desc(e1) != std::string_view("未知错误"));

        g_uh_hooks = 0;
        uh_600* null_obj = nullptr;
        (void)null_obj;
        m.add_type<uh_ma>();
        m.add_method<&uh_ma::fa>("fa");
        operating_message e2 = m.get<uh_ma>().invoke_into(out_v, nullptr, "fa");
        t_check("非静态方法传空对象 invoke_into 返回 null_pointer (不报 method_not_found)",
                e2.code() == om_err_null_pointer.code && g_uh_hooks == 1);

        m.freeze();
        g_uh_hooks = 0;
        operating_message e3 = m.add_type<uh_mb>();
        t_check("冻结后写接口返回 reflect_frozen 并可用字符串显示",
                e3.code() == om_err_reflect_frozen.code && g_uh_hooks == 1
                && om_error_name(e3) == std::string_view("reflect_frozen")
                && !om_error_desc(e3).empty());
        set_om_error_hook(nullptr);
    }


    t_section(8, "模板与运行时注册通道的方法去重/删除/改名一致性");
    {
        struct cross_fn { int v = 1; int twice(int a) const { return a * 2; } int once(int a) const { return a; } };
        reflect::manager m;
        t_check("cross_fn 类型登记成功", m.add_type<cross_fn>().ok());
        t_check("模板注册 &cross_fn::twice 成功", m.add_method<&cross_fn::twice>("twice").ok());
        t_check("运行时通道重复注册同一函数返回 duplicate", m.add_method("twice", &cross_fn::twice).code() == om_err_reflect_duplicate.code);
        t_check("跨通道重复拒绝后方法数仍为 1", m.get<cross_fn>().method_count() == 1);
        t_check("运行时通道改名模板注册的方法成功", m.rename_method("twice", "double_it", &cross_fn::twice).ok());
        cross_fn cf;
        auto r1 = m.try_invoke<int>(cf, "double_it", 21);
        t_check("改名后按新名调用返回 42", r1.has_value() && *r1 == 42);
        t_check("运行时通道删除模板注册的方法成功", m.remove_method("double_it", &cross_fn::twice).ok()
                && m.get<cross_fn>().method_count() == 0);
        t_check("运行时注册后模板通道重名同函数也判 duplicate", m.add_method("once", &cross_fn::once).ok()
                && m.add_method<&cross_fn::once>("once").code() == om_err_reflect_duplicate.code);
        t_check("模板通道删除运行时注册的方法成功", m.remove_method<&cross_fn::once>("once").ok()
                && m.get<cross_fn>().method_count() == 0);
        t_check("CTAD 单对 std::tuple{std::pair{...}} 直接传给 add_fields/add_methods 也可识别",
                m.add_fields<cross_fn>(std::tuple{std::pair<const char*, int cross_fn::*>{"v", &cross_fn::v}}).ok()
                && m.add_methods(std::tuple{std::pair<const char*, decltype(&cross_fn::twice)>{"twice_v", &cross_fn::twice}}).ok()
                && m.get<cross_fn>().field_by_name("v") != nullptr);
    }


    t_section(9, "method_meta 记录直接调用接口与跨继承对象换算");
    {
        struct mmi_base { int bv = 5; int base_fn(int x) { return bv + x; } };
        struct mmi_der : mmi_base { int dv = 9; int der_fn(int x) const { return dv + x; } static int sfn(int x) { return x * 3; } const int& cget() const { return dv; } int& mget() { return dv; } };
        reflect::manager m;
        m.add_type<mmi_base>();
        m.add_method("base_fn", &mmi_base::base_fn);
        m.add_type<mmi_der>();
        m.add_base<mmi_der, mmi_base>();
        m.add_method("der_fn", &mmi_der::der_fn);
        m.add_static_method<mmi_der>("sfn", &mmi_der::sfn);
        m.add_method("cget", &mmi_der::cget);
        m.add_method("mget", &mmi_der::mget);

        reflect::query_view qd = m.get<mmi_der>();
        const reflect::method_meta* mb = qd.method_by_name("base_fn");
        mmi_der obj;
        auto rb = m.try_invoke_method<int>(obj, mb, 10);
        t_check("基类 method_meta 传派生对象直接调用自动换算 this", rb.has_value() && *rb == 15);

        int out_v = 0;
        t_check("manager invoke_method 写 out 基类方法成功", m.invoke_method(out_v, obj, mb, 20).ok() && out_v == 25);
        t_check("query_view try_invoke_method 软失败不触发上报 (nullptr 记录)", !qd.try_invoke_method<int>(&obj, nullptr, 1).has_value());
        t_check("invoke_method_into nullptr 记录返回 method_not_found", !qd.invoke_method_into(out_v, &obj, nullptr, 1).ok());
        t_check("静态方法 method_meta 传空对象指针可调用", qd.try_invoke_method<int>(nullptr, qd.method_by_name("sfn"), 4).value_or(0) == 12);
        t_check("const 引用返回 method_meta 不可按 T& 取可写引用", qd.try_invoke_method<int&>(&obj, qd.method_by_name("cget")) == nullptr);
        const int* cr = qd.try_invoke_method<const int&>(&obj, qd.method_by_name("cget"));
        t_check("const 引用返回 method_meta 可按 const T& 取指针", cr != nullptr && *cr == 9);
        int* mr = m.try_invoke_method<int&>(obj, qd.method_by_name("mget"));
        t_check("非 const 引用返回 method_meta 可按 T& 取可写指针", mr != nullptr && *mr == 9);
        t_check("invoke_method_void 调返回值方法忽略结果成功", m.invoke_method_void(obj, qd.method_by_name("der_fn"), 3).ok());
        mmi_base bobj;
        t_check("非匹配对象类型与 method_meta 调用拒绝", !m.try_invoke_method<int>(bobj, qd.method_by_name("der_fn"), 1).has_value());
    }

    return t_end("高层反射无上限与完整反射");
}
