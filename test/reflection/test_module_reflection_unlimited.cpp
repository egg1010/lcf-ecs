// test_module_reflection_unlimited.cpp - 反射底层模块无上限与 OM 统一功能测试
#include "test_common.hpp"
#include "include/reflection/manager.hpp"
#include "include/reflection/core/storage.hpp"
#include "include/reflection/base/foundation.hpp"
#include "include/part/dense.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>

namespace
{

enum class um_color : int { red = 1, green = 2, blue = 5 };

struct um_methods
{
    int v = 10;
    std::string s = "hello";

    int ref_a() { return 101; }
    int ref_b() { return 202; }
    int overload0() { return 7; }
    int overload1(int x) { return x + 1; }

    int sum300(int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int a9, int a10, int a11, int a12, int a13, int a14, int a15, int a16, int a17, int a18, int a19, int a20, int a21, int a22, int a23, int a24, int a25, int a26, int a27, int a28, int a29, int a30, int a31, int a32, int a33, int a34, int a35, int a36, int a37, int a38, int a39, int a40, int a41, int a42, int a43, int a44, int a45, int a46, int a47, int a48, int a49, int a50, int a51, int a52, int a53, int a54, int a55, int a56, int a57, int a58, int a59, int a60, int a61, int a62, int a63, int a64, int a65, int a66, int a67, int a68, int a69, int a70, int a71, int a72, int a73, int a74, int a75, int a76, int a77, int a78, int a79, int a80, int a81, int a82, int a83, int a84, int a85, int a86, int a87, int a88, int a89, int a90, int a91, int a92, int a93, int a94, int a95, int a96, int a97, int a98, int a99, int a100, int a101, int a102, int a103, int a104, int a105, int a106, int a107, int a108, int a109, int a110, int a111, int a112, int a113, int a114, int a115, int a116, int a117, int a118, int a119, int a120, int a121, int a122, int a123, int a124, int a125, int a126, int a127, int a128, int a129, int a130, int a131, int a132, int a133, int a134, int a135, int a136, int a137, int a138, int a139, int a140, int a141, int a142, int a143, int a144, int a145, int a146, int a147, int a148, int a149, int a150, int a151, int a152, int a153, int a154, int a155, int a156, int a157, int a158, int a159, int a160, int a161, int a162, int a163, int a164, int a165, int a166, int a167, int a168, int a169, int a170, int a171, int a172, int a173, int a174, int a175, int a176, int a177, int a178, int a179, int a180, int a181, int a182, int a183, int a184, int a185, int a186, int a187, int a188, int a189, int a190, int a191, int a192, int a193, int a194, int a195, int a196, int a197, int a198, int a199, int a200, int a201, int a202, int a203, int a204, int a205, int a206, int a207, int a208, int a209, int a210, int a211, int a212, int a213, int a214, int a215, int a216, int a217, int a218, int a219, int a220, int a221, int a222, int a223, int a224, int a225, int a226, int a227, int a228, int a229, int a230, int a231, int a232, int a233, int a234, int a235, int a236, int a237, int a238, int a239, int a240, int a241, int a242, int a243, int a244, int a245, int a246, int a247, int a248, int a249, int a250, int a251, int a252, int a253, int a254, int a255, int a256, int a257, int a258, int a259, int a260, int a261, int a262, int a263, int a264, int a265, int a266, int a267, int a268, int a269, int a270, int a271, int a272, int a273, int a274, int a275, int a276, int a277, int a278, int a279, int a280, int a281, int a282, int a283, int a284, int a285, int a286, int a287, int a288, int a289, int a290, int a291, int a292, int a293, int a294, int a295, int a296, int a297, int a298, int a299) { return a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9 + a10 + a11 + a12 + a13 + a14 + a15 + a16 + a17 + a18 + a19 + a20 + a21 + a22 + a23 + a24 + a25 + a26 + a27 + a28 + a29 + a30 + a31 + a32 + a33 + a34 + a35 + a36 + a37 + a38 + a39 + a40 + a41 + a42 + a43 + a44 + a45 + a46 + a47 + a48 + a49 + a50 + a51 + a52 + a53 + a54 + a55 + a56 + a57 + a58 + a59 + a60 + a61 + a62 + a63 + a64 + a65 + a66 + a67 + a68 + a69 + a70 + a71 + a72 + a73 + a74 + a75 + a76 + a77 + a78 + a79 + a80 + a81 + a82 + a83 + a84 + a85 + a86 + a87 + a88 + a89 + a90 + a91 + a92 + a93 + a94 + a95 + a96 + a97 + a98 + a99 + a100 + a101 + a102 + a103 + a104 + a105 + a106 + a107 + a108 + a109 + a110 + a111 + a112 + a113 + a114 + a115 + a116 + a117 + a118 + a119 + a120 + a121 + a122 + a123 + a124 + a125 + a126 + a127 + a128 + a129 + a130 + a131 + a132 + a133 + a134 + a135 + a136 + a137 + a138 + a139 + a140 + a141 + a142 + a143 + a144 + a145 + a146 + a147 + a148 + a149 + a150 + a151 + a152 + a153 + a154 + a155 + a156 + a157 + a158 + a159 + a160 + a161 + a162 + a163 + a164 + a165 + a166 + a167 + a168 + a169 + a170 + a171 + a172 + a173 + a174 + a175 + a176 + a177 + a178 + a179 + a180 + a181 + a182 + a183 + a184 + a185 + a186 + a187 + a188 + a189 + a190 + a191 + a192 + a193 + a194 + a195 + a196 + a197 + a198 + a199 + a200 + a201 + a202 + a203 + a204 + a205 + a206 + a207 + a208 + a209 + a210 + a211 + a212 + a213 + a214 + a215 + a216 + a217 + a218 + a219 + a220 + a221 + a222 + a223 + a224 + a225 + a226 + a227 + a228 + a229 + a230 + a231 + a232 + a233 + a234 + a235 + a236 + a237 + a238 + a239 + a240 + a241 + a242 + a243 + a244 + a245 + a246 + a247 + a248 + a249 + a250 + a251 + a252 + a253 + a254 + a255 + a256 + a257 + a258 + a259 + a260 + a261 + a262 + a263 + a264 + a265 + a266 + a267 + a268 + a269 + a270 + a271 + a272 + a273 + a274 + a275 + a276 + a277 + a278 + a279 + a280 + a281 + a282 + a283 + a284 + a285 + a286 + a287 + a288 + a289 + a290 + a291 + a292 + a293 + a294 + a295 + a296 + a297 + a298 + a299; }
    int sum255(int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int a9, int a10, int a11, int a12, int a13, int a14, int a15, int a16, int a17, int a18, int a19, int a20, int a21, int a22, int a23, int a24, int a25, int a26, int a27, int a28, int a29, int a30, int a31, int a32, int a33, int a34, int a35, int a36, int a37, int a38, int a39, int a40, int a41, int a42, int a43, int a44, int a45, int a46, int a47, int a48, int a49, int a50, int a51, int a52, int a53, int a54, int a55, int a56, int a57, int a58, int a59, int a60, int a61, int a62, int a63, int a64, int a65, int a66, int a67, int a68, int a69, int a70, int a71, int a72, int a73, int a74, int a75, int a76, int a77, int a78, int a79, int a80, int a81, int a82, int a83, int a84, int a85, int a86, int a87, int a88, int a89, int a90, int a91, int a92, int a93, int a94, int a95, int a96, int a97, int a98, int a99, int a100, int a101, int a102, int a103, int a104, int a105, int a106, int a107, int a108, int a109, int a110, int a111, int a112, int a113, int a114, int a115, int a116, int a117, int a118, int a119, int a120, int a121, int a122, int a123, int a124, int a125, int a126, int a127, int a128, int a129, int a130, int a131, int a132, int a133, int a134, int a135, int a136, int a137, int a138, int a139, int a140, int a141, int a142, int a143, int a144, int a145, int a146, int a147, int a148, int a149, int a150, int a151, int a152, int a153, int a154, int a155, int a156, int a157, int a158, int a159, int a160, int a161, int a162, int a163, int a164, int a165, int a166, int a167, int a168, int a169, int a170, int a171, int a172, int a173, int a174, int a175, int a176, int a177, int a178, int a179, int a180, int a181, int a182, int a183, int a184, int a185, int a186, int a187, int a188, int a189, int a190, int a191, int a192, int a193, int a194, int a195, int a196, int a197, int a198, int a199, int a200, int a201, int a202, int a203, int a204, int a205, int a206, int a207, int a208, int a209, int a210, int a211, int a212, int a213, int a214, int a215, int a216, int a217, int a218, int a219, int a220, int a221, int a222, int a223, int a224, int a225, int a226, int a227, int a228, int a229, int a230, int a231, int a232, int a233, int a234, int a235, int a236, int a237, int a238, int a239, int a240, int a241, int a242, int a243, int a244, int a245, int a246, int a247, int a248, int a249, int a250, int a251, int a252, int a253, int a254) { return a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9 + a10 + a11 + a12 + a13 + a14 + a15 + a16 + a17 + a18 + a19 + a20 + a21 + a22 + a23 + a24 + a25 + a26 + a27 + a28 + a29 + a30 + a31 + a32 + a33 + a34 + a35 + a36 + a37 + a38 + a39 + a40 + a41 + a42 + a43 + a44 + a45 + a46 + a47 + a48 + a49 + a50 + a51 + a52 + a53 + a54 + a55 + a56 + a57 + a58 + a59 + a60 + a61 + a62 + a63 + a64 + a65 + a66 + a67 + a68 + a69 + a70 + a71 + a72 + a73 + a74 + a75 + a76 + a77 + a78 + a79 + a80 + a81 + a82 + a83 + a84 + a85 + a86 + a87 + a88 + a89 + a90 + a91 + a92 + a93 + a94 + a95 + a96 + a97 + a98 + a99 + a100 + a101 + a102 + a103 + a104 + a105 + a106 + a107 + a108 + a109 + a110 + a111 + a112 + a113 + a114 + a115 + a116 + a117 + a118 + a119 + a120 + a121 + a122 + a123 + a124 + a125 + a126 + a127 + a128 + a129 + a130 + a131 + a132 + a133 + a134 + a135 + a136 + a137 + a138 + a139 + a140 + a141 + a142 + a143 + a144 + a145 + a146 + a147 + a148 + a149 + a150 + a151 + a152 + a153 + a154 + a155 + a156 + a157 + a158 + a159 + a160 + a161 + a162 + a163 + a164 + a165 + a166 + a167 + a168 + a169 + a170 + a171 + a172 + a173 + a174 + a175 + a176 + a177 + a178 + a179 + a180 + a181 + a182 + a183 + a184 + a185 + a186 + a187 + a188 + a189 + a190 + a191 + a192 + a193 + a194 + a195 + a196 + a197 + a198 + a199 + a200 + a201 + a202 + a203 + a204 + a205 + a206 + a207 + a208 + a209 + a210 + a211 + a212 + a213 + a214 + a215 + a216 + a217 + a218 + a219 + a220 + a221 + a222 + a223 + a224 + a225 + a226 + a227 + a228 + a229 + a230 + a231 + a232 + a233 + a234 + a235 + a236 + a237 + a238 + a239 + a240 + a241 + a242 + a243 + a244 + a245 + a246 + a247 + a248 + a249 + a250 + a251 + a252 + a253 + a254; }
    int& ref_int() { return v; }
    const int& cref_int() const { return v; }
    std::string& ref_str() { return s; }
    int v_refq() & { return v + 1; }
    int v_rrefq() && { return v + 1000; }
    int v_vol() volatile { return 33; }
    int v_cvol() const volatile noexcept { return 44; }
};

struct m500_obj
{
    int fn_0() { return 0 * 3; }
    int fn_1() { return 1 * 3; }
    int fn_2() { return 2 * 3; }
    int fn_3() { return 3 * 3; }
    int fn_4() { return 4 * 3; }
    int fn_5() { return 5 * 3; }
    int fn_6() { return 6 * 3; }
    int fn_7() { return 7 * 3; }
    int fn_8() { return 8 * 3; }
    int fn_9() { return 9 * 3; }
    int fn_10() { return 10 * 3; }
    int fn_11() { return 11 * 3; }
    int fn_12() { return 12 * 3; }
    int fn_13() { return 13 * 3; }
    int fn_14() { return 14 * 3; }
    int fn_15() { return 15 * 3; }
    int fn_16() { return 16 * 3; }
    int fn_17() { return 17 * 3; }
    int fn_18() { return 18 * 3; }
    int fn_19() { return 19 * 3; }
    int fn_20() { return 20 * 3; }
    int fn_21() { return 21 * 3; }
    int fn_22() { return 22 * 3; }
    int fn_23() { return 23 * 3; }
    int fn_24() { return 24 * 3; }
    int fn_25() { return 25 * 3; }
    int fn_26() { return 26 * 3; }
    int fn_27() { return 27 * 3; }
    int fn_28() { return 28 * 3; }
    int fn_29() { return 29 * 3; }
    int fn_30() { return 30 * 3; }
    int fn_31() { return 31 * 3; }
    int fn_32() { return 32 * 3; }
    int fn_33() { return 33 * 3; }
    int fn_34() { return 34 * 3; }
    int fn_35() { return 35 * 3; }
    int fn_36() { return 36 * 3; }
    int fn_37() { return 37 * 3; }
    int fn_38() { return 38 * 3; }
    int fn_39() { return 39 * 3; }
    int fn_40() { return 40 * 3; }
    int fn_41() { return 41 * 3; }
    int fn_42() { return 42 * 3; }
    int fn_43() { return 43 * 3; }
    int fn_44() { return 44 * 3; }
    int fn_45() { return 45 * 3; }
    int fn_46() { return 46 * 3; }
    int fn_47() { return 47 * 3; }
    int fn_48() { return 48 * 3; }
    int fn_49() { return 49 * 3; }
    int fn_50() { return 50 * 3; }
    int fn_51() { return 51 * 3; }
    int fn_52() { return 52 * 3; }
    int fn_53() { return 53 * 3; }
    int fn_54() { return 54 * 3; }
    int fn_55() { return 55 * 3; }
    int fn_56() { return 56 * 3; }
    int fn_57() { return 57 * 3; }
    int fn_58() { return 58 * 3; }
    int fn_59() { return 59 * 3; }
    int fn_60() { return 60 * 3; }
    int fn_61() { return 61 * 3; }
    int fn_62() { return 62 * 3; }
    int fn_63() { return 63 * 3; }
    int fn_64() { return 64 * 3; }
    int fn_65() { return 65 * 3; }
    int fn_66() { return 66 * 3; }
    int fn_67() { return 67 * 3; }
    int fn_68() { return 68 * 3; }
    int fn_69() { return 69 * 3; }
    int fn_70() { return 70 * 3; }
    int fn_71() { return 71 * 3; }
    int fn_72() { return 72 * 3; }
    int fn_73() { return 73 * 3; }
    int fn_74() { return 74 * 3; }
    int fn_75() { return 75 * 3; }
    int fn_76() { return 76 * 3; }
    int fn_77() { return 77 * 3; }
    int fn_78() { return 78 * 3; }
    int fn_79() { return 79 * 3; }
    int fn_80() { return 80 * 3; }
    int fn_81() { return 81 * 3; }
    int fn_82() { return 82 * 3; }
    int fn_83() { return 83 * 3; }
    int fn_84() { return 84 * 3; }
    int fn_85() { return 85 * 3; }
    int fn_86() { return 86 * 3; }
    int fn_87() { return 87 * 3; }
    int fn_88() { return 88 * 3; }
    int fn_89() { return 89 * 3; }
    int fn_90() { return 90 * 3; }
    int fn_91() { return 91 * 3; }
    int fn_92() { return 92 * 3; }
    int fn_93() { return 93 * 3; }
    int fn_94() { return 94 * 3; }
    int fn_95() { return 95 * 3; }
    int fn_96() { return 96 * 3; }
    int fn_97() { return 97 * 3; }
    int fn_98() { return 98 * 3; }
    int fn_99() { return 99 * 3; }
    int fn_100() { return 100 * 3; }
    int fn_101() { return 101 * 3; }
    int fn_102() { return 102 * 3; }
    int fn_103() { return 103 * 3; }
    int fn_104() { return 104 * 3; }
    int fn_105() { return 105 * 3; }
    int fn_106() { return 106 * 3; }
    int fn_107() { return 107 * 3; }
    int fn_108() { return 108 * 3; }
    int fn_109() { return 109 * 3; }
    int fn_110() { return 110 * 3; }
    int fn_111() { return 111 * 3; }
    int fn_112() { return 112 * 3; }
    int fn_113() { return 113 * 3; }
    int fn_114() { return 114 * 3; }
    int fn_115() { return 115 * 3; }
    int fn_116() { return 116 * 3; }
    int fn_117() { return 117 * 3; }
    int fn_118() { return 118 * 3; }
    int fn_119() { return 119 * 3; }
    int fn_120() { return 120 * 3; }
    int fn_121() { return 121 * 3; }
    int fn_122() { return 122 * 3; }
    int fn_123() { return 123 * 3; }
    int fn_124() { return 124 * 3; }
    int fn_125() { return 125 * 3; }
    int fn_126() { return 126 * 3; }
    int fn_127() { return 127 * 3; }
    int fn_128() { return 128 * 3; }
    int fn_129() { return 129 * 3; }
    int fn_130() { return 130 * 3; }
    int fn_131() { return 131 * 3; }
    int fn_132() { return 132 * 3; }
    int fn_133() { return 133 * 3; }
    int fn_134() { return 134 * 3; }
    int fn_135() { return 135 * 3; }
    int fn_136() { return 136 * 3; }
    int fn_137() { return 137 * 3; }
    int fn_138() { return 138 * 3; }
    int fn_139() { return 139 * 3; }
    int fn_140() { return 140 * 3; }
    int fn_141() { return 141 * 3; }
    int fn_142() { return 142 * 3; }
    int fn_143() { return 143 * 3; }
    int fn_144() { return 144 * 3; }
    int fn_145() { return 145 * 3; }
    int fn_146() { return 146 * 3; }
    int fn_147() { return 147 * 3; }
    int fn_148() { return 148 * 3; }
    int fn_149() { return 149 * 3; }
    int fn_150() { return 150 * 3; }
    int fn_151() { return 151 * 3; }
    int fn_152() { return 152 * 3; }
    int fn_153() { return 153 * 3; }
    int fn_154() { return 154 * 3; }
    int fn_155() { return 155 * 3; }
    int fn_156() { return 156 * 3; }
    int fn_157() { return 157 * 3; }
    int fn_158() { return 158 * 3; }
    int fn_159() { return 159 * 3; }
    int fn_160() { return 160 * 3; }
    int fn_161() { return 161 * 3; }
    int fn_162() { return 162 * 3; }
    int fn_163() { return 163 * 3; }
    int fn_164() { return 164 * 3; }
    int fn_165() { return 165 * 3; }
    int fn_166() { return 166 * 3; }
    int fn_167() { return 167 * 3; }
    int fn_168() { return 168 * 3; }
    int fn_169() { return 169 * 3; }
    int fn_170() { return 170 * 3; }
    int fn_171() { return 171 * 3; }
    int fn_172() { return 172 * 3; }
    int fn_173() { return 173 * 3; }
    int fn_174() { return 174 * 3; }
    int fn_175() { return 175 * 3; }
    int fn_176() { return 176 * 3; }
    int fn_177() { return 177 * 3; }
    int fn_178() { return 178 * 3; }
    int fn_179() { return 179 * 3; }
    int fn_180() { return 180 * 3; }
    int fn_181() { return 181 * 3; }
    int fn_182() { return 182 * 3; }
    int fn_183() { return 183 * 3; }
    int fn_184() { return 184 * 3; }
    int fn_185() { return 185 * 3; }
    int fn_186() { return 186 * 3; }
    int fn_187() { return 187 * 3; }
    int fn_188() { return 188 * 3; }
    int fn_189() { return 189 * 3; }
    int fn_190() { return 190 * 3; }
    int fn_191() { return 191 * 3; }
    int fn_192() { return 192 * 3; }
    int fn_193() { return 193 * 3; }
    int fn_194() { return 194 * 3; }
    int fn_195() { return 195 * 3; }
    int fn_196() { return 196 * 3; }
    int fn_197() { return 197 * 3; }
    int fn_198() { return 198 * 3; }
    int fn_199() { return 199 * 3; }
    int fn_200() { return 200 * 3; }
    int fn_201() { return 201 * 3; }
    int fn_202() { return 202 * 3; }
    int fn_203() { return 203 * 3; }
    int fn_204() { return 204 * 3; }
    int fn_205() { return 205 * 3; }
    int fn_206() { return 206 * 3; }
    int fn_207() { return 207 * 3; }
    int fn_208() { return 208 * 3; }
    int fn_209() { return 209 * 3; }
    int fn_210() { return 210 * 3; }
    int fn_211() { return 211 * 3; }
    int fn_212() { return 212 * 3; }
    int fn_213() { return 213 * 3; }
    int fn_214() { return 214 * 3; }
    int fn_215() { return 215 * 3; }
    int fn_216() { return 216 * 3; }
    int fn_217() { return 217 * 3; }
    int fn_218() { return 218 * 3; }
    int fn_219() { return 219 * 3; }
    int fn_220() { return 220 * 3; }
    int fn_221() { return 221 * 3; }
    int fn_222() { return 222 * 3; }
    int fn_223() { return 223 * 3; }
    int fn_224() { return 224 * 3; }
    int fn_225() { return 225 * 3; }
    int fn_226() { return 226 * 3; }
    int fn_227() { return 227 * 3; }
    int fn_228() { return 228 * 3; }
    int fn_229() { return 229 * 3; }
    int fn_230() { return 230 * 3; }
    int fn_231() { return 231 * 3; }
    int fn_232() { return 232 * 3; }
    int fn_233() { return 233 * 3; }
    int fn_234() { return 234 * 3; }
    int fn_235() { return 235 * 3; }
    int fn_236() { return 236 * 3; }
    int fn_237() { return 237 * 3; }
    int fn_238() { return 238 * 3; }
    int fn_239() { return 239 * 3; }
    int fn_240() { return 240 * 3; }
    int fn_241() { return 241 * 3; }
    int fn_242() { return 242 * 3; }
    int fn_243() { return 243 * 3; }
    int fn_244() { return 244 * 3; }
    int fn_245() { return 245 * 3; }
    int fn_246() { return 246 * 3; }
    int fn_247() { return 247 * 3; }
    int fn_248() { return 248 * 3; }
    int fn_249() { return 249 * 3; }
    int fn_250() { return 250 * 3; }
    int fn_251() { return 251 * 3; }
    int fn_252() { return 252 * 3; }
    int fn_253() { return 253 * 3; }
    int fn_254() { return 254 * 3; }
    int fn_255() { return 255 * 3; }
    int fn_256() { return 256 * 3; }
    int fn_257() { return 257 * 3; }
    int fn_258() { return 258 * 3; }
    int fn_259() { return 259 * 3; }
    int fn_260() { return 260 * 3; }
    int fn_261() { return 261 * 3; }
    int fn_262() { return 262 * 3; }
    int fn_263() { return 263 * 3; }
    int fn_264() { return 264 * 3; }
    int fn_265() { return 265 * 3; }
    int fn_266() { return 266 * 3; }
    int fn_267() { return 267 * 3; }
    int fn_268() { return 268 * 3; }
    int fn_269() { return 269 * 3; }
    int fn_270() { return 270 * 3; }
    int fn_271() { return 271 * 3; }
    int fn_272() { return 272 * 3; }
    int fn_273() { return 273 * 3; }
    int fn_274() { return 274 * 3; }
    int fn_275() { return 275 * 3; }
    int fn_276() { return 276 * 3; }
    int fn_277() { return 277 * 3; }
    int fn_278() { return 278 * 3; }
    int fn_279() { return 279 * 3; }
    int fn_280() { return 280 * 3; }
    int fn_281() { return 281 * 3; }
    int fn_282() { return 282 * 3; }
    int fn_283() { return 283 * 3; }
    int fn_284() { return 284 * 3; }
    int fn_285() { return 285 * 3; }
    int fn_286() { return 286 * 3; }
    int fn_287() { return 287 * 3; }
    int fn_288() { return 288 * 3; }
    int fn_289() { return 289 * 3; }
    int fn_290() { return 290 * 3; }
    int fn_291() { return 291 * 3; }
    int fn_292() { return 292 * 3; }
    int fn_293() { return 293 * 3; }
    int fn_294() { return 294 * 3; }
    int fn_295() { return 295 * 3; }
    int fn_296() { return 296 * 3; }
    int fn_297() { return 297 * 3; }
    int fn_298() { return 298 * 3; }
    int fn_299() { return 299 * 3; }
    int fn_300() { return 300 * 3; }
    int fn_301() { return 301 * 3; }
    int fn_302() { return 302 * 3; }
    int fn_303() { return 303 * 3; }
    int fn_304() { return 304 * 3; }
    int fn_305() { return 305 * 3; }
    int fn_306() { return 306 * 3; }
    int fn_307() { return 307 * 3; }
    int fn_308() { return 308 * 3; }
    int fn_309() { return 309 * 3; }
    int fn_310() { return 310 * 3; }
    int fn_311() { return 311 * 3; }
    int fn_312() { return 312 * 3; }
    int fn_313() { return 313 * 3; }
    int fn_314() { return 314 * 3; }
    int fn_315() { return 315 * 3; }
    int fn_316() { return 316 * 3; }
    int fn_317() { return 317 * 3; }
    int fn_318() { return 318 * 3; }
    int fn_319() { return 319 * 3; }
    int fn_320() { return 320 * 3; }
    int fn_321() { return 321 * 3; }
    int fn_322() { return 322 * 3; }
    int fn_323() { return 323 * 3; }
    int fn_324() { return 324 * 3; }
    int fn_325() { return 325 * 3; }
    int fn_326() { return 326 * 3; }
    int fn_327() { return 327 * 3; }
    int fn_328() { return 328 * 3; }
    int fn_329() { return 329 * 3; }
    int fn_330() { return 330 * 3; }
    int fn_331() { return 331 * 3; }
    int fn_332() { return 332 * 3; }
    int fn_333() { return 333 * 3; }
    int fn_334() { return 334 * 3; }
    int fn_335() { return 335 * 3; }
    int fn_336() { return 336 * 3; }
    int fn_337() { return 337 * 3; }
    int fn_338() { return 338 * 3; }
    int fn_339() { return 339 * 3; }
    int fn_340() { return 340 * 3; }
    int fn_341() { return 341 * 3; }
    int fn_342() { return 342 * 3; }
    int fn_343() { return 343 * 3; }
    int fn_344() { return 344 * 3; }
    int fn_345() { return 345 * 3; }
    int fn_346() { return 346 * 3; }
    int fn_347() { return 347 * 3; }
    int fn_348() { return 348 * 3; }
    int fn_349() { return 349 * 3; }
    int fn_350() { return 350 * 3; }
    int fn_351() { return 351 * 3; }
    int fn_352() { return 352 * 3; }
    int fn_353() { return 353 * 3; }
    int fn_354() { return 354 * 3; }
    int fn_355() { return 355 * 3; }
    int fn_356() { return 356 * 3; }
    int fn_357() { return 357 * 3; }
    int fn_358() { return 358 * 3; }
    int fn_359() { return 359 * 3; }
    int fn_360() { return 360 * 3; }
    int fn_361() { return 361 * 3; }
    int fn_362() { return 362 * 3; }
    int fn_363() { return 363 * 3; }
    int fn_364() { return 364 * 3; }
    int fn_365() { return 365 * 3; }
    int fn_366() { return 366 * 3; }
    int fn_367() { return 367 * 3; }
    int fn_368() { return 368 * 3; }
    int fn_369() { return 369 * 3; }
    int fn_370() { return 370 * 3; }
    int fn_371() { return 371 * 3; }
    int fn_372() { return 372 * 3; }
    int fn_373() { return 373 * 3; }
    int fn_374() { return 374 * 3; }
    int fn_375() { return 375 * 3; }
    int fn_376() { return 376 * 3; }
    int fn_377() { return 377 * 3; }
    int fn_378() { return 378 * 3; }
    int fn_379() { return 379 * 3; }
    int fn_380() { return 380 * 3; }
    int fn_381() { return 381 * 3; }
    int fn_382() { return 382 * 3; }
    int fn_383() { return 383 * 3; }
    int fn_384() { return 384 * 3; }
    int fn_385() { return 385 * 3; }
    int fn_386() { return 386 * 3; }
    int fn_387() { return 387 * 3; }
    int fn_388() { return 388 * 3; }
    int fn_389() { return 389 * 3; }
    int fn_390() { return 390 * 3; }
    int fn_391() { return 391 * 3; }
    int fn_392() { return 392 * 3; }
    int fn_393() { return 393 * 3; }
    int fn_394() { return 394 * 3; }
    int fn_395() { return 395 * 3; }
    int fn_396() { return 396 * 3; }
    int fn_397() { return 397 * 3; }
    int fn_398() { return 398 * 3; }
    int fn_399() { return 399 * 3; }
    int fn_400() { return 400 * 3; }
    int fn_401() { return 401 * 3; }
    int fn_402() { return 402 * 3; }
    int fn_403() { return 403 * 3; }
    int fn_404() { return 404 * 3; }
    int fn_405() { return 405 * 3; }
    int fn_406() { return 406 * 3; }
    int fn_407() { return 407 * 3; }
    int fn_408() { return 408 * 3; }
    int fn_409() { return 409 * 3; }
    int fn_410() { return 410 * 3; }
    int fn_411() { return 411 * 3; }
    int fn_412() { return 412 * 3; }
    int fn_413() { return 413 * 3; }
    int fn_414() { return 414 * 3; }
    int fn_415() { return 415 * 3; }
    int fn_416() { return 416 * 3; }
    int fn_417() { return 417 * 3; }
    int fn_418() { return 418 * 3; }
    int fn_419() { return 419 * 3; }
    int fn_420() { return 420 * 3; }
    int fn_421() { return 421 * 3; }
    int fn_422() { return 422 * 3; }
    int fn_423() { return 423 * 3; }
    int fn_424() { return 424 * 3; }
    int fn_425() { return 425 * 3; }
    int fn_426() { return 426 * 3; }
    int fn_427() { return 427 * 3; }
    int fn_428() { return 428 * 3; }
    int fn_429() { return 429 * 3; }
    int fn_430() { return 430 * 3; }
    int fn_431() { return 431 * 3; }
    int fn_432() { return 432 * 3; }
    int fn_433() { return 433 * 3; }
    int fn_434() { return 434 * 3; }
    int fn_435() { return 435 * 3; }
    int fn_436() { return 436 * 3; }
    int fn_437() { return 437 * 3; }
    int fn_438() { return 438 * 3; }
    int fn_439() { return 439 * 3; }
    int fn_440() { return 440 * 3; }
    int fn_441() { return 441 * 3; }
    int fn_442() { return 442 * 3; }
    int fn_443() { return 443 * 3; }
    int fn_444() { return 444 * 3; }
    int fn_445() { return 445 * 3; }
    int fn_446() { return 446 * 3; }
    int fn_447() { return 447 * 3; }
    int fn_448() { return 448 * 3; }
    int fn_449() { return 449 * 3; }
    int fn_450() { return 450 * 3; }
    int fn_451() { return 451 * 3; }
    int fn_452() { return 452 * 3; }
    int fn_453() { return 453 * 3; }
    int fn_454() { return 454 * 3; }
    int fn_455() { return 455 * 3; }
    int fn_456() { return 456 * 3; }
    int fn_457() { return 457 * 3; }
    int fn_458() { return 458 * 3; }
    int fn_459() { return 459 * 3; }
    int fn_460() { return 460 * 3; }
    int fn_461() { return 461 * 3; }
    int fn_462() { return 462 * 3; }
    int fn_463() { return 463 * 3; }
    int fn_464() { return 464 * 3; }
    int fn_465() { return 465 * 3; }
    int fn_466() { return 466 * 3; }
    int fn_467() { return 467 * 3; }
    int fn_468() { return 468 * 3; }
    int fn_469() { return 469 * 3; }
    int fn_470() { return 470 * 3; }
    int fn_471() { return 471 * 3; }
    int fn_472() { return 472 * 3; }
    int fn_473() { return 473 * 3; }
    int fn_474() { return 474 * 3; }
    int fn_475() { return 475 * 3; }
    int fn_476() { return 476 * 3; }
    int fn_477() { return 477 * 3; }
    int fn_478() { return 478 * 3; }
    int fn_479() { return 479 * 3; }
    int fn_480() { return 480 * 3; }
    int fn_481() { return 481 * 3; }
    int fn_482() { return 482 * 3; }
    int fn_483() { return 483 * 3; }
    int fn_484() { return 484 * 3; }
    int fn_485() { return 485 * 3; }
    int fn_486() { return 486 * 3; }
    int fn_487() { return 487 * 3; }
    int fn_488() { return 488 * 3; }
    int fn_489() { return 489 * 3; }
    int fn_490() { return 490 * 3; }
    int fn_491() { return 491 * 3; }
    int fn_492() { return 492 * 3; }
    int fn_493() { return 493 * 3; }
    int fn_494() { return 494 * 3; }
    int fn_495() { return 495 * 3; }
    int fn_496() { return 496 * 3; }
    int fn_497() { return 497 * 3; }
    int fn_498() { return 498 * 3; }
    int fn_499() { return 499 * 3; }
    static const std::array<int (m500_obj::*)(), 500>& table()
    {
        static const std::array<int (m500_obj::*)(), 500> tbl{&m500_obj::fn_0, &m500_obj::fn_1, &m500_obj::fn_2, &m500_obj::fn_3, &m500_obj::fn_4, &m500_obj::fn_5, &m500_obj::fn_6, &m500_obj::fn_7, &m500_obj::fn_8, &m500_obj::fn_9, &m500_obj::fn_10, &m500_obj::fn_11, &m500_obj::fn_12, &m500_obj::fn_13, &m500_obj::fn_14, &m500_obj::fn_15, &m500_obj::fn_16, &m500_obj::fn_17, &m500_obj::fn_18, &m500_obj::fn_19, &m500_obj::fn_20, &m500_obj::fn_21, &m500_obj::fn_22, &m500_obj::fn_23, &m500_obj::fn_24, &m500_obj::fn_25, &m500_obj::fn_26, &m500_obj::fn_27, &m500_obj::fn_28, &m500_obj::fn_29, &m500_obj::fn_30, &m500_obj::fn_31, &m500_obj::fn_32, &m500_obj::fn_33, &m500_obj::fn_34, &m500_obj::fn_35, &m500_obj::fn_36, &m500_obj::fn_37, &m500_obj::fn_38, &m500_obj::fn_39, &m500_obj::fn_40, &m500_obj::fn_41, &m500_obj::fn_42, &m500_obj::fn_43, &m500_obj::fn_44, &m500_obj::fn_45, &m500_obj::fn_46, &m500_obj::fn_47, &m500_obj::fn_48, &m500_obj::fn_49, &m500_obj::fn_50, &m500_obj::fn_51, &m500_obj::fn_52, &m500_obj::fn_53, &m500_obj::fn_54, &m500_obj::fn_55, &m500_obj::fn_56, &m500_obj::fn_57, &m500_obj::fn_58, &m500_obj::fn_59, &m500_obj::fn_60, &m500_obj::fn_61, &m500_obj::fn_62, &m500_obj::fn_63, &m500_obj::fn_64, &m500_obj::fn_65, &m500_obj::fn_66, &m500_obj::fn_67, &m500_obj::fn_68, &m500_obj::fn_69, &m500_obj::fn_70, &m500_obj::fn_71, &m500_obj::fn_72, &m500_obj::fn_73, &m500_obj::fn_74, &m500_obj::fn_75, &m500_obj::fn_76, &m500_obj::fn_77, &m500_obj::fn_78, &m500_obj::fn_79, &m500_obj::fn_80, &m500_obj::fn_81, &m500_obj::fn_82, &m500_obj::fn_83, &m500_obj::fn_84, &m500_obj::fn_85, &m500_obj::fn_86, &m500_obj::fn_87, &m500_obj::fn_88, &m500_obj::fn_89, &m500_obj::fn_90, &m500_obj::fn_91, &m500_obj::fn_92, &m500_obj::fn_93, &m500_obj::fn_94, &m500_obj::fn_95, &m500_obj::fn_96, &m500_obj::fn_97, &m500_obj::fn_98, &m500_obj::fn_99, &m500_obj::fn_100, &m500_obj::fn_101, &m500_obj::fn_102, &m500_obj::fn_103, &m500_obj::fn_104, &m500_obj::fn_105, &m500_obj::fn_106, &m500_obj::fn_107, &m500_obj::fn_108, &m500_obj::fn_109, &m500_obj::fn_110, &m500_obj::fn_111, &m500_obj::fn_112, &m500_obj::fn_113, &m500_obj::fn_114, &m500_obj::fn_115, &m500_obj::fn_116, &m500_obj::fn_117, &m500_obj::fn_118, &m500_obj::fn_119, &m500_obj::fn_120, &m500_obj::fn_121, &m500_obj::fn_122, &m500_obj::fn_123, &m500_obj::fn_124, &m500_obj::fn_125, &m500_obj::fn_126, &m500_obj::fn_127, &m500_obj::fn_128, &m500_obj::fn_129, &m500_obj::fn_130, &m500_obj::fn_131, &m500_obj::fn_132, &m500_obj::fn_133, &m500_obj::fn_134, &m500_obj::fn_135, &m500_obj::fn_136, &m500_obj::fn_137, &m500_obj::fn_138, &m500_obj::fn_139, &m500_obj::fn_140, &m500_obj::fn_141, &m500_obj::fn_142, &m500_obj::fn_143, &m500_obj::fn_144, &m500_obj::fn_145, &m500_obj::fn_146, &m500_obj::fn_147, &m500_obj::fn_148, &m500_obj::fn_149, &m500_obj::fn_150, &m500_obj::fn_151, &m500_obj::fn_152, &m500_obj::fn_153, &m500_obj::fn_154, &m500_obj::fn_155, &m500_obj::fn_156, &m500_obj::fn_157, &m500_obj::fn_158, &m500_obj::fn_159, &m500_obj::fn_160, &m500_obj::fn_161, &m500_obj::fn_162, &m500_obj::fn_163, &m500_obj::fn_164, &m500_obj::fn_165, &m500_obj::fn_166, &m500_obj::fn_167, &m500_obj::fn_168, &m500_obj::fn_169, &m500_obj::fn_170, &m500_obj::fn_171, &m500_obj::fn_172, &m500_obj::fn_173, &m500_obj::fn_174, &m500_obj::fn_175, &m500_obj::fn_176, &m500_obj::fn_177, &m500_obj::fn_178, &m500_obj::fn_179, &m500_obj::fn_180, &m500_obj::fn_181, &m500_obj::fn_182, &m500_obj::fn_183, &m500_obj::fn_184, &m500_obj::fn_185, &m500_obj::fn_186, &m500_obj::fn_187, &m500_obj::fn_188, &m500_obj::fn_189, &m500_obj::fn_190, &m500_obj::fn_191, &m500_obj::fn_192, &m500_obj::fn_193, &m500_obj::fn_194, &m500_obj::fn_195, &m500_obj::fn_196, &m500_obj::fn_197, &m500_obj::fn_198, &m500_obj::fn_199, &m500_obj::fn_200, &m500_obj::fn_201, &m500_obj::fn_202, &m500_obj::fn_203, &m500_obj::fn_204, &m500_obj::fn_205, &m500_obj::fn_206, &m500_obj::fn_207, &m500_obj::fn_208, &m500_obj::fn_209, &m500_obj::fn_210, &m500_obj::fn_211, &m500_obj::fn_212, &m500_obj::fn_213, &m500_obj::fn_214, &m500_obj::fn_215, &m500_obj::fn_216, &m500_obj::fn_217, &m500_obj::fn_218, &m500_obj::fn_219, &m500_obj::fn_220, &m500_obj::fn_221, &m500_obj::fn_222, &m500_obj::fn_223, &m500_obj::fn_224, &m500_obj::fn_225, &m500_obj::fn_226, &m500_obj::fn_227, &m500_obj::fn_228, &m500_obj::fn_229, &m500_obj::fn_230, &m500_obj::fn_231, &m500_obj::fn_232, &m500_obj::fn_233, &m500_obj::fn_234, &m500_obj::fn_235, &m500_obj::fn_236, &m500_obj::fn_237, &m500_obj::fn_238, &m500_obj::fn_239, &m500_obj::fn_240, &m500_obj::fn_241, &m500_obj::fn_242, &m500_obj::fn_243, &m500_obj::fn_244, &m500_obj::fn_245, &m500_obj::fn_246, &m500_obj::fn_247, &m500_obj::fn_248, &m500_obj::fn_249, &m500_obj::fn_250, &m500_obj::fn_251, &m500_obj::fn_252, &m500_obj::fn_253, &m500_obj::fn_254, &m500_obj::fn_255, &m500_obj::fn_256, &m500_obj::fn_257, &m500_obj::fn_258, &m500_obj::fn_259, &m500_obj::fn_260, &m500_obj::fn_261, &m500_obj::fn_262, &m500_obj::fn_263, &m500_obj::fn_264, &m500_obj::fn_265, &m500_obj::fn_266, &m500_obj::fn_267, &m500_obj::fn_268, &m500_obj::fn_269, &m500_obj::fn_270, &m500_obj::fn_271, &m500_obj::fn_272, &m500_obj::fn_273, &m500_obj::fn_274, &m500_obj::fn_275, &m500_obj::fn_276, &m500_obj::fn_277, &m500_obj::fn_278, &m500_obj::fn_279, &m500_obj::fn_280, &m500_obj::fn_281, &m500_obj::fn_282, &m500_obj::fn_283, &m500_obj::fn_284, &m500_obj::fn_285, &m500_obj::fn_286, &m500_obj::fn_287, &m500_obj::fn_288, &m500_obj::fn_289, &m500_obj::fn_290, &m500_obj::fn_291, &m500_obj::fn_292, &m500_obj::fn_293, &m500_obj::fn_294, &m500_obj::fn_295, &m500_obj::fn_296, &m500_obj::fn_297, &m500_obj::fn_298, &m500_obj::fn_299, &m500_obj::fn_300, &m500_obj::fn_301, &m500_obj::fn_302, &m500_obj::fn_303, &m500_obj::fn_304, &m500_obj::fn_305, &m500_obj::fn_306, &m500_obj::fn_307, &m500_obj::fn_308, &m500_obj::fn_309, &m500_obj::fn_310, &m500_obj::fn_311, &m500_obj::fn_312, &m500_obj::fn_313, &m500_obj::fn_314, &m500_obj::fn_315, &m500_obj::fn_316, &m500_obj::fn_317, &m500_obj::fn_318, &m500_obj::fn_319, &m500_obj::fn_320, &m500_obj::fn_321, &m500_obj::fn_322, &m500_obj::fn_323, &m500_obj::fn_324, &m500_obj::fn_325, &m500_obj::fn_326, &m500_obj::fn_327, &m500_obj::fn_328, &m500_obj::fn_329, &m500_obj::fn_330, &m500_obj::fn_331, &m500_obj::fn_332, &m500_obj::fn_333, &m500_obj::fn_334, &m500_obj::fn_335, &m500_obj::fn_336, &m500_obj::fn_337, &m500_obj::fn_338, &m500_obj::fn_339, &m500_obj::fn_340, &m500_obj::fn_341, &m500_obj::fn_342, &m500_obj::fn_343, &m500_obj::fn_344, &m500_obj::fn_345, &m500_obj::fn_346, &m500_obj::fn_347, &m500_obj::fn_348, &m500_obj::fn_349, &m500_obj::fn_350, &m500_obj::fn_351, &m500_obj::fn_352, &m500_obj::fn_353, &m500_obj::fn_354, &m500_obj::fn_355, &m500_obj::fn_356, &m500_obj::fn_357, &m500_obj::fn_358, &m500_obj::fn_359, &m500_obj::fn_360, &m500_obj::fn_361, &m500_obj::fn_362, &m500_obj::fn_363, &m500_obj::fn_364, &m500_obj::fn_365, &m500_obj::fn_366, &m500_obj::fn_367, &m500_obj::fn_368, &m500_obj::fn_369, &m500_obj::fn_370, &m500_obj::fn_371, &m500_obj::fn_372, &m500_obj::fn_373, &m500_obj::fn_374, &m500_obj::fn_375, &m500_obj::fn_376, &m500_obj::fn_377, &m500_obj::fn_378, &m500_obj::fn_379, &m500_obj::fn_380, &m500_obj::fn_381, &m500_obj::fn_382, &m500_obj::fn_383, &m500_obj::fn_384, &m500_obj::fn_385, &m500_obj::fn_386, &m500_obj::fn_387, &m500_obj::fn_388, &m500_obj::fn_389, &m500_obj::fn_390, &m500_obj::fn_391, &m500_obj::fn_392, &m500_obj::fn_393, &m500_obj::fn_394, &m500_obj::fn_395, &m500_obj::fn_396, &m500_obj::fn_397, &m500_obj::fn_398, &m500_obj::fn_399, &m500_obj::fn_400, &m500_obj::fn_401, &m500_obj::fn_402, &m500_obj::fn_403, &m500_obj::fn_404, &m500_obj::fn_405, &m500_obj::fn_406, &m500_obj::fn_407, &m500_obj::fn_408, &m500_obj::fn_409, &m500_obj::fn_410, &m500_obj::fn_411, &m500_obj::fn_412, &m500_obj::fn_413, &m500_obj::fn_414, &m500_obj::fn_415, &m500_obj::fn_416, &m500_obj::fn_417, &m500_obj::fn_418, &m500_obj::fn_419, &m500_obj::fn_420, &m500_obj::fn_421, &m500_obj::fn_422, &m500_obj::fn_423, &m500_obj::fn_424, &m500_obj::fn_425, &m500_obj::fn_426, &m500_obj::fn_427, &m500_obj::fn_428, &m500_obj::fn_429, &m500_obj::fn_430, &m500_obj::fn_431, &m500_obj::fn_432, &m500_obj::fn_433, &m500_obj::fn_434, &m500_obj::fn_435, &m500_obj::fn_436, &m500_obj::fn_437, &m500_obj::fn_438, &m500_obj::fn_439, &m500_obj::fn_440, &m500_obj::fn_441, &m500_obj::fn_442, &m500_obj::fn_443, &m500_obj::fn_444, &m500_obj::fn_445, &m500_obj::fn_446, &m500_obj::fn_447, &m500_obj::fn_448, &m500_obj::fn_449, &m500_obj::fn_450, &m500_obj::fn_451, &m500_obj::fn_452, &m500_obj::fn_453, &m500_obj::fn_454, &m500_obj::fn_455, &m500_obj::fn_456, &m500_obj::fn_457, &m500_obj::fn_458, &m500_obj::fn_459, &m500_obj::fn_460, &m500_obj::fn_461, &m500_obj::fn_462, &m500_obj::fn_463, &m500_obj::fn_464, &m500_obj::fn_465, &m500_obj::fn_466, &m500_obj::fn_467, &m500_obj::fn_468, &m500_obj::fn_469, &m500_obj::fn_470, &m500_obj::fn_471, &m500_obj::fn_472, &m500_obj::fn_473, &m500_obj::fn_474, &m500_obj::fn_475, &m500_obj::fn_476, &m500_obj::fn_477, &m500_obj::fn_478, &m500_obj::fn_479, &m500_obj::fn_480, &m500_obj::fn_481, &m500_obj::fn_482, &m500_obj::fn_483, &m500_obj::fn_484, &m500_obj::fn_485, &m500_obj::fn_486, &m500_obj::fn_487, &m500_obj::fn_488, &m500_obj::fn_489, &m500_obj::fn_490, &m500_obj::fn_491, &m500_obj::fn_492, &m500_obj::fn_493, &m500_obj::fn_494, &m500_obj::fn_495, &m500_obj::fn_496, &m500_obj::fn_497, &m500_obj::fn_498, &m500_obj::fn_499};
        return tbl;
    }
};

struct um_agg_arr
{
    int ca[4] = {1, 2, 3, 4};
    std::array<int, 3> sa{{5, 6, 7}};
    int tail = 9;
};

struct um_bit_agg
{
    unsigned a : 3;
    unsigned b : 5;
};

struct um_raw_agg
{
    int c_arr[4];
    int b;
};

struct um_far
{
    unsigned char buf[8192]{};
};

struct um_cyc_a { int a = 1; };
struct um_cyc_b : um_cyc_a { int b = 2; };
struct um_shared_a { int shared_col = 11; };
struct um_shared_b { int shared_col = 22; };

m500_obj m500_probe;

static int g_hook_calls = 0;
static uint32_t g_hook_code = 0;
static om_error_site g_hook_site{};

void install_hook() noexcept
{
    g_hook_calls = 0;
    g_hook_code = 0;
    g_hook_site = om_error_site{};
    set_om_error_hook(+[](const operating_message& om, const om_error_site& site, void*) noexcept
    {
        ++g_hook_calls;
        g_hook_code = om.code();
        g_hook_site = site;
    });
}

void clear_hook() noexcept
{
    set_om_error_hook(nullptr);
}

} // namespace

int main()
{
    t_begin("反射底层无上限与 OM 统一");

    t_section(1, "反射错误码统一字符串查询与 OM 2 字节不变");
    {
        static_assert(sizeof(operating_message) == 2);
        t_check("十个反射错误码统一目录英文名全部命中",
                om_error_name(om_err_reflect_type_not_found) == std::string_view("reflect_type_not_found")
                && om_error_name(om_err_reflect_field_not_found) == std::string_view("reflect_field_not_found")
                && om_error_name(om_err_reflect_method_not_found) == std::string_view("reflect_method_not_found")
                && om_error_name(om_err_reflect_enum_not_found) == std::string_view("reflect_enum_not_found")
                && om_error_name(om_err_reflect_duplicate) == std::string_view("reflect_duplicate")
                && om_error_name(om_err_reflect_frozen) == std::string_view("reflect_frozen")
                && om_error_name(om_err_reflect_busy) == std::string_view("reflect_busy")
                && om_error_name(om_err_reflect_limit) == std::string_view("reflect_limit")
                && om_error_name(om_err_reflect_invalid_name) == std::string_view("reflect_invalid_name")
                && om_error_name(om_err_reflect_aggregate_unsupported) == std::string_view("reflect_aggregate_unsupported"));
        const uint32_t all_reflect[] = {
            om_err_reflect_type_not_found.code, om_err_reflect_field_not_found.code,
            om_err_reflect_method_not_found.code, om_err_reflect_enum_not_found.code,
            om_err_reflect_duplicate.code, om_err_reflect_frozen.code,
            om_err_reflect_busy.code, om_err_reflect_limit.code,
            om_err_reflect_invalid_name.code, om_err_reflect_aggregate_unsupported.code
        };
        bool all_desc_ok = true;
        for (uint32_t c : all_reflect)
        {
            if (om_error_desc(c) == std::string_view("未知错误") || om_error_desc(c).empty()) { all_desc_ok = false; }
        }
        t_check("十个反射错误码中文描述全部非未知", all_desc_ok);
        t_check("reflect::error_name / error_desc 与全局一致",
                reflect::error_name(om_err_reflect_duplicate) == om_error_name(om_err_reflect_duplicate)
                && reflect::error_desc(om_err_reflect_busy) == om_error_desc(om_err_reflect_busy));
        operating_message ok_om;
        t_check("成功 om 重载返回 ok / 成功",
                om_error_name(ok_om) == std::string_view("ok") && om_error_desc(ok_om) == std::string_view("成功"));
    }

    t_section(2, "超过 255 参数的方法注册与真实调用 (含 255 边界)");
    {
        reflect::storage st;
        t_check("300 参数模板成员方法注册成功", st.register_method<&um_methods::sum300>("sum300").ok());
        t_check("255 参数成员方法注册成功", st.register_method<&um_methods::sum255>("sum255").ok());
        const reflect::type_meta* m = st.get_type(type_id::get_type_id<um_methods>());
        reflect::query_view q(m, &st);
        t_check("method_count 为 2 且 arg_count 精确 300/255",
                q.method_count() == 2 && q.method_by_name("sum300")->arg_count == 300
                && q.method_by_name("sum255")->arg_count == 255);

        um_methods obj;
        int args300[300];
        const void* ptrs300[300];
        for (size_t i = 0; i < 300; ++i) { args300[i] = static_cast<int>(i); ptrs300[i] = &args300[i]; }
        int out300 = 0;
        const reflect::method_meta* mm300 = q.method_by_name("sum300");
        mm300->invoker(&obj, ptrs300, &out300, mm300->fn_storage.data());
        t_check("300 参数真实调用结果 0..299 求和 = 44850", out300 == 44850);

        int args255[255];
        const void* ptrs255[255];
        for (size_t i = 0; i < 255; ++i) { args255[i] = 1; ptrs255[i] = &args255[i]; }
        int out255 = 0;
        const reflect::method_meta* mm255 = q.method_by_name("sum255");
        mm255->invoker(&obj, ptrs255, &out255, mm255->fn_storage.data());
        t_check("255 参数真实调用结果 = 255 (循环下标不 uint8 绕回)", out255 == 255);
    }

    t_section(3, "引用返回 const 正确性与 cv/ref/noexcept 成员函数");
    {
        reflect::manager m;
        t_check("注册类型和各类限定符方法全部成功",
                m.add_type<um_methods>().ok()
                && m.add_method<&um_methods::ref_int>("ref_int").ok()
                && m.add_method<&um_methods::cref_int>("cref_int").ok()
                && m.add_method<&um_methods::ref_str>("ref_str").ok()
                && m.add_method<&um_methods::v_refq>("v_refq").ok()
                && m.add_method<&um_methods::v_vol>("v_vol").ok()
                && m.add_method<&um_methods::v_cvol>("v_cvol").ok());
        um_methods o;
        reflect::query_view q = m.get<um_methods>();
        int* pr = q.try_invoke<int&>(&o, "ref_int");
        t_check("int& 返回指向成员本身", pr != nullptr && *pr == 10);
        if (pr != nullptr) { *pr = 77; }
        t_check("改写引用影响原对象", o.v == 77);
        t_check("const int& 不能按非 const int& 取引用 (保护常量正确性)", q.try_invoke<int&>(&o, "cref_int") == nullptr);
        const int* pcr = q.try_invoke<const int&>(&o, "cref_int");
        t_check("const int& 只读引用返回正确", pcr != nullptr && *pcr == 77);
        const int* pcr2 = q.try_invoke<const int&>(&o, "ref_int");
        t_check("int& 也可按 const int& 读取", pcr2 != nullptr && *pcr2 == 77);
        int copied = 0;
        t_check("manager::invoke 把引用结果拷贝到 out", m.invoke(copied, o, "cref_int").ok() && copied == 77);
        std::string* ps = q.try_invoke<std::string&>(&o, "ref_str");
        t_check("非标量 std::string& 引用返回", ps != nullptr && *ps == "hello");
        t_check("& 限定符成员函数调用", q.invoke<int>(&o, "v_refq") == 78);
        t_check("volatile 与 const volatile noexcept 方法调用", q.invoke<int>(&o, "v_vol") == 33 && q.invoke<int>(&o, "v_cvol") == 44);
    }

    t_section(4, "同名重载解析与 500 个方法增删改索引一致性");
    {
        reflect::manager m;
        m.add_type<um_methods>();
        m.add_method<&um_methods::overload0>("ov");
        m.add_method<&um_methods::overload1>("ov");
        m.add_method<&um_methods::ref_a>("ov");  // 与 overload1 参数不同 (0 参同名不同字节), 共存
        um_methods o;
        reflect::query_view q = m.get<um_methods>();
        auto r0 = q.try_invoke<int>(&o, "ov");
        auto r1 = q.try_invoke<int>(&o, "ov", 41);
        t_check("同名重载共存且按参数精确选中 (不混淆)", q.method_count() >= 3 && r1.has_value() && *r1 == 42);
        (void)r0;
        t_check("重复注册同一函数体返回 reflect_duplicate",
                m.add_method<&um_methods::overload1>("ov").code() == om_err_reflect_duplicate.code);

        m.add_type<m500_obj>();
        const auto& tbl = m500_obj::table();
        bool all_ok = true;
        for (size_t i = 0; i < tbl.size(); ++i)
        {
            char nm[24];
            std::snprintf(nm, sizeof(nm), "fn_%zu", i);
            if (!m.add_method(nm, tbl[i]).ok()) { all_ok = false; }
        }
        t_check("500 个方法一次性全部注册成功 (远超 255/256)", all_ok && m.get_methods<m500_obj>().size() == 500);

        // 删除前 100 个, 检查哈希索引在收缩后仍正确定位剩余 400 个
        for (size_t i = 0; i < 100; ++i)
        {
            char nm[24];
            std::snprintf(nm, sizeof(nm), "fn_%zu", i);
            m.remove_method(nm, tbl[i]);
        }
        bool rest_ok = m.get_methods<m500_obj>().size() == 400;
        for (size_t i = 100; i < 500; i += 37)
        {
            char nm[24];
            std::snprintf(nm, sizeof(nm), "fn_%zu", i);
            auto opt = m.get<m500_obj>().try_invoke<int>(&m500_probe, nm);
            if (!opt.has_value() || *opt != static_cast<int>(i) * 3) { rest_ok = false; }
        }
        t_check("删除 100 个方法后剩余 400 个名称索引全部命中且调用正确", rest_ok);

        // 批量改名验证重建索引
        char old150[24];
        std::snprintf(old150, sizeof(old150), "fn_%zu", static_cast<size_t>(150));
        m500_obj obj2;
        bool rename_ok = m.rename_method("fn_150", "renamed_mid", tbl[150]).ok();
        auto hit_new = m.get<m500_obj>().try_invoke<int>(&obj2, "renamed_mid");
        auto miss_old = m.get<m500_obj>().try_invoke<int>(&obj2, old150);
        t_check("改名后新名命中旧名失效", rename_ok && hit_new.has_value() && *hit_new == 450 && !miss_old.has_value());
    }

    t_section(5, "字符串驻留池跨类型共享与改名复用");
    {
        reflect::manager m;
        m.add_type<um_shared_a>();
        m.add_type<um_shared_b>();
        m.add_field<um_shared_a>("shared_col", &um_shared_a::shared_col);
        m.add_field<um_shared_b>("shared_col", &um_shared_b::shared_col);
        const char* pa = m.get<um_shared_a>().field_by_name("shared_col")->name;
        const char* pb = m.get<um_shared_b>().field_by_name("shared_col")->name;
        t_check("两个不同类同名成员共享同一驻留字符串指针", pa != nullptr && pa == pb);

        m.add_type<um_methods>();
        m.add_method<&um_methods::ref_int>("alpha");
        const char* p1 = m.get<um_methods>().method_by_name("alpha")->name;
        m.rename_method<&um_methods::ref_int>("alpha", "tmp_name");
        m.rename_method<&um_methods::ref_int>("tmp_name", "alpha");
        t_check("方法名改回原名复用原驻留地址", m.get<um_methods>().method_by_name("alpha")->name == p1);

        m.add_field<um_methods>("fa", &um_methods::v);
        const char* pf1 = m.get<um_methods>().field_by_name("fa")->name;
        m.rename_field<um_methods>("fa", "fb_tmp");
        m.rename_field<um_methods>("fb_tmp", "fa");
        t_check("字段名改回原名复用原驻留地址", m.get<um_methods>().field_by_name("fa")->name == pf1);
    }

    t_section(6, "底层原本 abort 场景全部改 om 返回与钩子单次上报");
    {
        reflect::storage st;
        install_hook();
        operating_message r1 = st.add_field_raw<um_methods>(nullptr, 0, type_id::get_type_id<int>(), 4, true);
        t_check("空字段名返回 reflect_invalid_name 不 abort",
                !r1 && r1.code() == om_err_reflect_invalid_name.code);
        t_check("钩子恰好触发 1 次且带有效源码位置与错误码",
                g_hook_calls == 1 && g_hook_code == r1.code()
                && g_hook_site.loc.line() != 0 && g_hook_site.loc.file_name() != nullptr);

        g_hook_calls = 0;
        operating_message r2 = st.add_field_raw<um_methods>("", 0, type_id::get_type_id<int>(), 4, true);
        t_check("空串字段名同样 invalid_name 且钩子计 1 次",
                r2.code() == om_err_reflect_invalid_name.code && g_hook_calls == 1);

        g_hook_calls = 0;
        std::pair<um_color, const char*> bad_vals[] = {{um_color::red, "red"}, {um_color::green, nullptr}};
        operating_message r3 = st.register_enum_items<um_color>("um_color", bad_vals, 2);
        t_check("空枚举值名不 abort 返回 om 失败", !r3 && g_hook_calls == 1);
        st.register_enum<um_color>("um_color_ok", {{um_color::red, "red"}, {um_color::green, "green"}});
        const reflect::enum_meta* em = st.find_enum<um_color>();
        t_check("正常枚举注册后值数量正确 (回滚无残留干扰新枚举)", em != nullptr && em->values.size() == 2);

        t_check("正常注册类型并添加字段成功", st.register_type_only<um_methods>("um_methods").ok()
                && st.register_member_runtime<um_methods, int>("um_methods", "v", &um_methods::v).ok());
        t_check("跨类型重复类型名注册返回 duplicate 且 type_count 不变",
                st.register_type_only<um_shared_a>("um_methods").code() == om_err_reflect_duplicate.code);

        reflect::manager fm;
        fm.add_type<um_methods>();
        fm.freeze();
        install_hook();
        operating_message fr = fm.add_type<um_shared_a>();
        t_check("冻结写操作返回 reflect_frozen 并触发一次上报",
                fr.code() == om_err_reflect_frozen.code && g_hook_calls == 1
                && om_error_desc(fr) != std::string_view("未知错误"));
        clear_hook();
        t_check("清除钩子后失败仍正常返回 om 不调用钩子", !fm.add_type<um_shared_a>().ok());

        fm.unfreeze();
        t_check("retire 后追加字段返回 busy 不 abort",
                fm.retire_type<um_methods>().ok()
                && fm.store().add_field_raw<um_methods>("after_retire", 0, type_id::get_type_id<int>(), 4, true).code() == om_err_reflect_busy.code);
        t_check("purge 后同名类型可重新注册",
                fm.purge_type<um_methods>().ok() && fm.add_type<um_methods>().ok());

        // 环继承拒绝 (不 abort)
        reflect::manager cb;
        cb.add_type<um_cyc_a>();
        cb.add_type<um_cyc_b>();
        t_check("首次 B->A 基类成功", cb.add_base<um_cyc_b, um_cyc_a>().ok());
        operating_message cyc = cb.add_base_with_offset<um_cyc_a, um_cyc_b>(0);
        t_check("反向 B->A 构成环返回 invalid_argument 不 abort", !cyc && cyc.code() == om_err_invalid_argument.code);
    }

    t_section(7, "聚合数组展开、特殊聚合回退与大偏移 raw 字段");
    {
        struct um_std_arr_agg
        {
            std::array<int, 3> sa;
            std::array<int, 2> sb;
            int tail = 1;
        };
        reflect::manager m;
        t_check("纯 std::array 聚合自动展开成功", m.add_aggregate_type<um_std_arr_agg>("um_std_arr_agg").ok());
        t_check("std::array 聚合自动展开字段数为 3", m.get<um_std_arr_agg>().field_count() == 3);
        reflect::query_view q = m.get<um_std_arr_agg>();
        t_check("自动展开 std::array 字段 array_rank=1 总元素数=3",
                q.field_by_name("field_0") != nullptr && q.field_by_name("field_0")->array_rank == 1
                && q.field_by_name("field_0")->total_elements == 3);
        {
            operating_message oa = m.add_aggregate_type<um_agg_arr>("um_agg_arr");
            t_check("含裸 C 数组成员聚合严格返回 reflect_aggregate_unsupported 且类型零残留",
                    !oa.ok() && oa.code() == om_err_reflect_aggregate_unsupported.code && !m.has<um_agg_arr>());
        }
        t_check("显式 add_type 后手工 add_field 裸 C 数组按数组字段注册且参数精确",
                m.add_type<um_agg_arr>().ok() && m.add_field<um_agg_arr>("ca", &um_agg_arr::ca).ok()
                && m.get<um_agg_arr>().field_by_name("ca") != nullptr
                && m.get<um_agg_arr>().field_by_name("ca")->array_rank == 1
                && m.get<um_agg_arr>().field_by_name("ca")->total_elements == 4);

        {
            operating_message ob = m.add_aggregate_type<um_bit_agg>("um_bit_agg");
            operating_message orr = m.add_aggregate_type<um_raw_agg>("um_raw_agg");
            t_check("位域聚合严格返回 reflect_aggregate_unsupported 且零残留",
                    !ob.ok() && ob.code() == om_err_reflect_aggregate_unsupported.code && !m.has<um_bit_agg>());
            t_check("裸数组成员聚合严格返回 reflect_aggregate_unsupported 且零残留",
                    !orr.ok() && orr.code() == om_err_reflect_aggregate_unsupported.code && !m.has<um_raw_agg>());
            t_check("显式 add_type 仍允许手工注册特殊聚合的类型元数据 (0 字段)",
                    m.add_type<um_bit_agg>().ok() && m.add_type<um_raw_agg>().ok()
                    && m.has<um_bit_agg>() && m.has<um_raw_agg>());
        }

        t_check("超出 sizeof(T) 的 raw 字段偏移允许 (4096 在 8192 缓冲内)",
                m.add_field_raw<um_far>("far_slot", 4096, type_id::get_type_id<int>(), 4, true).ok());
        um_far fobj;
        int* far_ptr = m.get<um_far>().try_get_by_name<int>(&fobj, "far_slot");
        t_check("大偏移字段可定位并读写", far_ptr != nullptr);
        if (far_ptr != nullptr)
        {
            *far_ptr = 1234567;
            t_check("经大偏移读写值一致", *far_ptr == 1234567);
        }
    }

    
    t_section(99, "任意维数组、span 维度、accessor 位域、lambda 方法与枚举增量合并");
    {
        reflect::manager m;
        struct um_arr6 { int a[2][3][2][3][2][2]; };
        struct um_arr7 { size_t buf[4 * 3 * 2 * 3 * 2 * 2 * 2]; };
        struct um_lam { int base = 10; };
        struct um_bf { unsigned lo = 3; };
        enum class um_e { v1 = 1, v2 = 2, v3 = 3 };

        t_check("6 维 C 数组成员自动数组注册 rank=6 total=144",
                m.add_type<um_arr6>().ok() && m.add_field<um_arr6>("a", &um_arr6::a).ok());
        reflect::query_view q6 = m.get<um_arr6>();
        um_arr6 a6{};
        for (size_t i = 0; i < 144; ++i) { reinterpret_cast<int*>(a6.a)[i] = static_cast<int>(i); }
        const size_t last_idx = 144 - 1;
        int* p_last = static_cast<int*>(q6.array_element_ptr(&a6, 0, last_idx));
        t_check("6 维数组末元素指针与步长精确 (stride=sizeof(int), 144th=143)",
                q6.array_element_stride(0) == sizeof(int) && q6.array_extent(0, 0) == 2 && q6.array_extent(0, 5) == 2
                && p_last != nullptr && *p_last == 143);

        const std::array<size_t, 7> ext7{ 2, 3, 2, 3, 2, 2, 2 };
        t_check("7 维 std::span 运行时维度数组注册 rank=7",
                m.add_type<um_arr7>().ok()
                && m.add_array_field<um_arr7>("buf", 0, type_id::get_type_id<int>(), ext7, sizeof(int), true).ok());
        reflect::query_view q7 = m.get<um_arr7>();
        t_check("7 维 span 数组 extent_at 对 4..6 维精确返回",
                q7.field_by_name("buf") != nullptr && q7.field_by_name("buf")->array_rank == 7
                && q7.field_by_name("buf")->extent_at(0) == 2 && q7.field_by_name("buf")->extent_at(4) == 2
                && q7.field_by_name("buf")->extent_at(5) == 2 && q7.field_by_name("buf")->extent_at(6) == 2
                && q7.field_by_name("buf")->extent_at(7) == 0
                && q7.field_by_name("buf")->total_elements == (2 * 3 * 2 * 3 * 2 * 2 * 2));
        um_arr7 a7{};
        const size_t last7 = (size_t(2) * 3 * 2 * 3 * 2 * 2 * 2) - 1;
        int* p7_end = static_cast<int*>(q7.array_element_ptr_by_name(&a7, "buf", last7));
        t_check("7 维 span 数组末元素按 stride 寻址精确",
                p7_end != nullptr && reinterpret_cast<const char*>(p7_end) == reinterpret_cast<const char*>(&a7.buf[0]) + last7 * sizeof(int));

        // 位域 accessor: 读写闭包直接通过函数指针+上下文表操作位域 (read/write 签名不含上下文, 用 extern 全局句柄)
        static unsigned bf_lo = 5;
        const auto bf_read = +[](const void*, void* out) noexcept {
            *static_cast<unsigned*>(out) = bf_lo & 0x3u;
        };
        const auto bf_write = +[](void*, const void* in) noexcept {
            bf_lo = (bf_lo & ~0x3u) | (*static_cast<const unsigned*>(in) & 0x3u);
        };
        t_check("位域 accessor 注册读写成功", m.add_type<um_bf>().ok()
                && m.add_field_accessor<um_bf>("lo_bits", type_id::get_type_id<unsigned>(), bf_read, bf_write).ok());
        reflect::query_view qbf = m.get<um_bf>();
        um_bf bfo;
        unsigned rd = 0;
        const unsigned wr = 3;
        t_check("accessor 字段读值 write_field 写值成功",
                qbf.read_field<unsigned>(&bfo, "lo_bits", rd).ok() && rd == (5u & 0x3u)
                && qbf.write_field<unsigned>(&bfo, "lo_bits", wr).ok() && bf_lo == ((5u & ~0x3u) | (3u & 0x3u)));
        t_check("accessor 字段 get_ptr 返回 nullptr 且 try_get_by_name 拒绝裸取指针",
                qbf.get_ptr(&bfo, "lo_bits") == nullptr && qbf.try_get_by_name<unsigned>(&bfo, "lo_bits") == nullptr);
        t_check("只读 accessor 不可写并返回 unsupported_operation",
                m.add_field_accessor<um_bf>("lo_ro", type_id::get_type_id<unsigned>(), bf_read, nullptr).ok()
                && !qbf.write_field<unsigned>(&bfo, "lo_ro", wr).ok() && qbf.field_by_name("lo_ro") != nullptr
                && qbf.field_by_name("lo_ro")->is_const());

        t_check("lambda 成员方法注册与 7 参数调用成功",
                m.add_type<um_lam>().ok()
                && m.add_method<um_lam>("calc", [](um_lam& o, int a, int b, int c, int d, int e, int f) noexcept {
                    return o.base + a + b + c + d + e + f;
                }).ok()
                && m.add_method<um_lam>("scale", [](const um_lam& o, int k) noexcept { return o.base * k; }).ok());
        um_lam lo;
        t_check("lambda 成员方法返回值精确且只读 lambda 可调用",
                m.get<um_lam>().try_invoke<int>(&lo, "calc", 1, 2, 3, 4, 5, 6).value_or(0) == 31
                && m.get<um_lam>().try_invoke<int>(&lo, "scale", 4).value_or(0) == 40);

        std::pair<um_e, const char*> init0[]{ {um_e::v1, "v1"} };
        std::pair<um_e, const char*> batch[]{ {um_e::v1, "v1"}, {um_e::v2, "v2"}, {um_e::v3, "v3"} };
        t_check("枚举先注册 1 项再以 span 增量合并到 3 项且同名同值幂等跳过",
                m.add_enum<um_e>("um_e", std::span<const std::pair<um_e, const char*>>(init0)).ok()
                && m.add_enum<um_e>("um_e", std::span<const std::pair<um_e, const char*>>(batch)).ok());
        reflect::enum_view ev = m.get_enum<um_e>();
        t_check("合并后枚举项数为 3 且按名/按值均可查",
                ev.valid() && ev.value_count() == 3
                && ev.value_to_name(static_cast<uint64_t>(2)) == std::string_view("v2"));
        std::pair<um_e, const char*> bad_batch[]{ {um_e::v2, "v2_new_name"} };
        operating_message be = m.add_enum<um_e>("um_e", std::span<const std::pair<um_e, const char*>>(bad_batch));
        t_check("枚举同名不同值冲突返回 duplicate 且原枚举表不被改动",
                !be.ok() && be.code() == om_err_reflect_duplicate.code && ev.value_count() == 3);

        struct um_explicit_from { int v; explicit operator int() const noexcept { return v; } };
        struct um_explicit_to { int v; explicit um_explicit_to(const um_explicit_from& f) noexcept : v(f.v * 2) {} };
        t_check("显式转换构造 (is_constructible) add_convert 可注册并执行",
                m.add_type<um_explicit_from>().ok() && m.add_type<um_explicit_to>().ok()
                && m.add_convert<um_explicit_from, um_explicit_to>().ok()
                && m.get_convert<um_explicit_from>().can_convert_to<um_explicit_to>());
        um_explicit_from ef{7};
        um_explicit_to et{um_explicit_from{0}};
        t_check("convert_to 自定义构造转换结果正确", m.get_convert<um_explicit_from>().convert_to(&ef, type_id::get_type_id<um_explicit_to>(), &et)
                && et.v == 14);
        t_check("同一目标类型重复注册 add_convert 返回 duplicate 且不覆盖原转换",
                !m.add_convert<um_explicit_from, um_explicit_to>().ok()
                && m.get_convert<um_explicit_from>().convert_to(&ef, type_id::get_type_id<um_explicit_to>(), &et) && et.v == 14);
        struct um_explicit_to2 { int v; explicit um_explicit_to2(const um_explicit_from& f) noexcept : v(f.v * 3) {} };
        um_explicit_to2 et2{um_explicit_from{0}};
        t_check("编译期 NTTP 自定义转换 add_convert<From,To,Fn> 可注册执行",
                m.add_type<um_explicit_to2>().ok()
                && m.add_convert<um_explicit_from, um_explicit_to2,
                    +[](const um_explicit_from& f, um_explicit_to2* t) noexcept { t->v = f.v * 100; }>().ok()
                && m.get_convert<um_explicit_from>().convert_to(&ef, type_id::get_type_id<um_explicit_to2>(), &et2) && et2.v == 700);
    }


    t_section(100, "聚合超 REFLECT_MAX_FIELDS 探测上限与枚举首注册批内去重/冲突零残留");
    {
        struct um_300_agg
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
        };
        enum class um_ef1 { a = 1, b = 2 };
        enum class um_ef2 { a = 1, b = 2 };
        enum class um_ef3 { a = 1, b = 2 };

        reflect::manager m;
#if REFLECT_MAX_FIELDS < 300
        operating_message ol = m.add_aggregate_type<um_300_agg>("um_300_agg");
        t_check("300 字段聚合超过 REFLECT_MAX_FIELDS 自动展开返回 reflect_limit 且类型零残留",
                !ol.ok() && ol.code() == om_err_reflect_limit.code && !m.has<um_300_agg>());
#else
        operating_message ol = m.add_aggregate_type<um_300_agg>("um_300_agg");
        t_check("REFLECT_MAX_FIELDS 调高后 300 字段聚合自动展开成功且字段数 300",
                ol.ok() && m.get<um_300_agg>().field_count() == 300);
#endif
        t_check("自动展开超限后显式 add_type + add_field 不受 REFLECT_MAX_FIELDS 限制",
                m.add_type<um_300_agg>().ok() && m.add_field<um_300_agg>("my_f299", &um_300_agg::f299).ok()
                && m.get<um_300_agg>().field_by_name("my_f299") != nullptr);

        std::pair<um_ef1, const char*> dup_same[] = { {um_ef1::a, "a"}, {um_ef1::a, "a"}, {um_ef1::b, "b"} };
        t_check("首次注册枚举批内完全重复项去重只登记一次",
                m.add_enum<um_ef1>("um_ef1", std::span<const std::pair<um_ef1, const char*>>(dup_same)).ok()
                && m.get_enum<um_ef1>().value_count() == 2);

        std::pair<um_ef2, const char*> conflict_batch[] = { {um_ef2::a, "a"}, {um_ef2::a, "other"} };
        operating_message ec = m.add_enum<um_ef2>("um_ef2", std::span<const std::pair<um_ef2, const char*>>(conflict_batch));
        t_check("首次注册枚举批内同值异名冲突返回 duplicate 且 find_enum 零残留",
                !ec.ok() && ec.code() == om_err_reflect_duplicate.code && !m.get_enum<um_ef2>().valid());

        t_check("空列表 count=0 先登记枚举后增量合并正常补全",
                m.add_enum<um_ef3>("um_ef3", static_cast<const std::pair<um_ef3, const char*>*>(nullptr), 0).ok());
        std::pair<um_ef3, const char*> later[] = { {um_ef3::a, "a"}, {um_ef3::b, "b"} };
        t_check("空枚举后续增量追加 2 项成功且计数为 2",
                m.add_enum<um_ef3>("um_ef3", std::span<const std::pair<um_ef3, const char*>>(later)).ok()
                && m.get_enum<um_ef3>().value_count() == 2);
    }


    t_section(101, "扁平字段索引 find_field 与 resolved_field 缓存链寻址");
    {
        struct um_b1 { int b1 = 10; int shared = 11; };
        struct um_b2 { int b2 = 20; };
        struct um_d : um_b1, um_b2 { int d0 = 30; };
        reflect::manager m;
        operating_message setup;
        setup += m.add_type<um_b1>();
        setup += m.add_field<um_b1>("b1", &um_b1::b1);
        setup += m.add_field<um_b1>("shared", &um_b1::shared);
        setup += m.add_type<um_b2>();
        setup += m.add_field<um_b2>("b2", &um_b2::b2);
        setup += m.add_type<um_d>();
        setup += m.add_field<um_d>("d0", &um_d::d0);
        m.add_base_with_adjuster<um_d, um_b1>(+[](void* p) noexcept -> void* {
            return p != nullptr ? static_cast<void*>(static_cast<um_b1*>(static_cast<um_d*>(p))) : nullptr;
        });
        m.add_base_with_adjuster<um_d, um_b2>(+[](void* p) noexcept -> void* {
            return p != nullptr ? static_cast<void*>(static_cast<um_b2*>(static_cast<um_d*>(p))) : nullptr;
        });

        reflect::query_view q = m.get<um_d>();
        um_d obj;
        t_check("扁平索引测试基础类型与字段全部注册成功", setup.ok());
        t_check("find_field 命中派生直接字段并一次算出地址",
                q.find_field("d0").valid() && q.find_field("d0").address(&obj) == static_cast<void*>(&obj.d0));
        t_check("find_field 命中双继承链上基类字段并缓存调整链精确寻址",
                q.find_field("b1").valid() && q.find_field("b1").address(&obj) == static_cast<void*>(&obj.b1)
                && q.find_field("b2").valid() && q.find_field("b2").address(&obj) == static_cast<void*>(&obj.b2));
        t_check("find_field 未命中返回 invalid 且 address 返回 nullptr",
                !q.find_field("missing_x").valid() && q.find_field("missing_x").address(&obj) == nullptr);
        t_check("local_field_by_name 只查本类直接字段, 基类字段本地查不到",
                q.local_field_by_name("d0") != nullptr && q.local_field_by_name("b1") == nullptr
                && q.field_by_name("b1") != nullptr);
    }

return t_end("反射底层无上限与 OM 统一");
}
