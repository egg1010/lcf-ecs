#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <new>
#include <optional>
#include <source_location>
#include <string_view>
#include <type_traits>
#include <utility>

#include "config/reflect_config.hpp"
#include "part/dense.hpp"
#include "part/fnv1a.hpp"
#include "part/force_inline.hpp"
#include "part/operating_message.hpp"
#include "part/type/type_id.hpp"
#include "part/type/void_any.hpp"
#include "reflection/base/foundation.hpp"

// aggregate.hpp - 聚合类型字段计数与遍历
// 命名空间: reflect

// ============================================================================

// aggregate_traverse_pp.hpp - 预处理器宏库 (自动生成)

// === 基础工具 ===
#define REFLECT_CAT(a, b) REFLECT_CAT_I(a, b)
#define REFLECT_CAT_I(a, b) a ## b

// === REFLECT_REPEAT: 生成 0..N-1 无逗号序列 ===
#define REFLECT_REPEAT(n, M, data) REFLECT_CAT(REFLECT_R_, n)(M, data)
#define REFLECT_R_0(M, data)
#define REFLECT_R_1(M, data) REFLECT_R_0(M, data) M(0, data)
#define REFLECT_R_2(M, data) REFLECT_R_1(M, data) M(1, data)
#define REFLECT_R_3(M, data) REFLECT_R_2(M, data) M(2, data)
#define REFLECT_R_4(M, data) REFLECT_R_3(M, data) M(3, data)
#define REFLECT_R_5(M, data) REFLECT_R_4(M, data) M(4, data)
#define REFLECT_R_6(M, data) REFLECT_R_5(M, data) M(5, data)
#define REFLECT_R_7(M, data) REFLECT_R_6(M, data) M(6, data)
#define REFLECT_R_8(M, data) REFLECT_R_7(M, data) M(7, data)
#define REFLECT_R_9(M, data) REFLECT_R_8(M, data) M(8, data)
#define REFLECT_R_10(M, data) REFLECT_R_9(M, data) M(9, data)
#define REFLECT_R_11(M, data) REFLECT_R_10(M, data) M(10, data)
#define REFLECT_R_12(M, data) REFLECT_R_11(M, data) M(11, data)
#define REFLECT_R_13(M, data) REFLECT_R_12(M, data) M(12, data)
#define REFLECT_R_14(M, data) REFLECT_R_13(M, data) M(13, data)
#define REFLECT_R_15(M, data) REFLECT_R_14(M, data) M(14, data)
#define REFLECT_R_16(M, data) REFLECT_R_15(M, data) M(15, data)
#define REFLECT_R_17(M, data) REFLECT_R_16(M, data) M(16, data)
#define REFLECT_R_18(M, data) REFLECT_R_17(M, data) M(17, data)
#define REFLECT_R_19(M, data) REFLECT_R_18(M, data) M(18, data)
#define REFLECT_R_20(M, data) REFLECT_R_19(M, data) M(19, data)
#define REFLECT_R_21(M, data) REFLECT_R_20(M, data) M(20, data)
#define REFLECT_R_22(M, data) REFLECT_R_21(M, data) M(21, data)
#define REFLECT_R_23(M, data) REFLECT_R_22(M, data) M(22, data)
#define REFLECT_R_24(M, data) REFLECT_R_23(M, data) M(23, data)
#define REFLECT_R_25(M, data) REFLECT_R_24(M, data) M(24, data)
#define REFLECT_R_26(M, data) REFLECT_R_25(M, data) M(25, data)
#define REFLECT_R_27(M, data) REFLECT_R_26(M, data) M(26, data)
#define REFLECT_R_28(M, data) REFLECT_R_27(M, data) M(27, data)
#define REFLECT_R_29(M, data) REFLECT_R_28(M, data) M(28, data)
#define REFLECT_R_30(M, data) REFLECT_R_29(M, data) M(29, data)
#define REFLECT_R_31(M, data) REFLECT_R_30(M, data) M(30, data)
#define REFLECT_R_32(M, data) REFLECT_R_31(M, data) M(31, data)
#define REFLECT_R_33(M, data) REFLECT_R_32(M, data) M(32, data)
#define REFLECT_R_34(M, data) REFLECT_R_33(M, data) M(33, data)
#define REFLECT_R_35(M, data) REFLECT_R_34(M, data) M(34, data)
#define REFLECT_R_36(M, data) REFLECT_R_35(M, data) M(35, data)
#define REFLECT_R_37(M, data) REFLECT_R_36(M, data) M(36, data)
#define REFLECT_R_38(M, data) REFLECT_R_37(M, data) M(37, data)
#define REFLECT_R_39(M, data) REFLECT_R_38(M, data) M(38, data)
#define REFLECT_R_40(M, data) REFLECT_R_39(M, data) M(39, data)
#define REFLECT_R_41(M, data) REFLECT_R_40(M, data) M(40, data)
#define REFLECT_R_42(M, data) REFLECT_R_41(M, data) M(41, data)
#define REFLECT_R_43(M, data) REFLECT_R_42(M, data) M(42, data)
#define REFLECT_R_44(M, data) REFLECT_R_43(M, data) M(43, data)
#define REFLECT_R_45(M, data) REFLECT_R_44(M, data) M(44, data)
#define REFLECT_R_46(M, data) REFLECT_R_45(M, data) M(45, data)
#define REFLECT_R_47(M, data) REFLECT_R_46(M, data) M(46, data)
#define REFLECT_R_48(M, data) REFLECT_R_47(M, data) M(47, data)
#define REFLECT_R_49(M, data) REFLECT_R_48(M, data) M(48, data)
#define REFLECT_R_50(M, data) REFLECT_R_49(M, data) M(49, data)
#define REFLECT_R_51(M, data) REFLECT_R_50(M, data) M(50, data)
#define REFLECT_R_52(M, data) REFLECT_R_51(M, data) M(51, data)
#define REFLECT_R_53(M, data) REFLECT_R_52(M, data) M(52, data)
#define REFLECT_R_54(M, data) REFLECT_R_53(M, data) M(53, data)
#define REFLECT_R_55(M, data) REFLECT_R_54(M, data) M(54, data)
#define REFLECT_R_56(M, data) REFLECT_R_55(M, data) M(55, data)
#define REFLECT_R_57(M, data) REFLECT_R_56(M, data) M(56, data)
#define REFLECT_R_58(M, data) REFLECT_R_57(M, data) M(57, data)
#define REFLECT_R_59(M, data) REFLECT_R_58(M, data) M(58, data)
#define REFLECT_R_60(M, data) REFLECT_R_59(M, data) M(59, data)
#define REFLECT_R_61(M, data) REFLECT_R_60(M, data) M(60, data)
#define REFLECT_R_62(M, data) REFLECT_R_61(M, data) M(61, data)
#define REFLECT_R_63(M, data) REFLECT_R_62(M, data) M(62, data)
#define REFLECT_R_64(M, data) REFLECT_R_63(M, data) M(63, data)
#define REFLECT_R_65(M, data) REFLECT_R_64(M, data) M(64, data)
#define REFLECT_R_66(M, data) REFLECT_R_65(M, data) M(65, data)
#define REFLECT_R_67(M, data) REFLECT_R_66(M, data) M(66, data)
#define REFLECT_R_68(M, data) REFLECT_R_67(M, data) M(67, data)
#define REFLECT_R_69(M, data) REFLECT_R_68(M, data) M(68, data)
#define REFLECT_R_70(M, data) REFLECT_R_69(M, data) M(69, data)
#define REFLECT_R_71(M, data) REFLECT_R_70(M, data) M(70, data)
#define REFLECT_R_72(M, data) REFLECT_R_71(M, data) M(71, data)
#define REFLECT_R_73(M, data) REFLECT_R_72(M, data) M(72, data)
#define REFLECT_R_74(M, data) REFLECT_R_73(M, data) M(73, data)
#define REFLECT_R_75(M, data) REFLECT_R_74(M, data) M(74, data)
#define REFLECT_R_76(M, data) REFLECT_R_75(M, data) M(75, data)
#define REFLECT_R_77(M, data) REFLECT_R_76(M, data) M(76, data)
#define REFLECT_R_78(M, data) REFLECT_R_77(M, data) M(77, data)
#define REFLECT_R_79(M, data) REFLECT_R_78(M, data) M(78, data)
#define REFLECT_R_80(M, data) REFLECT_R_79(M, data) M(79, data)
#define REFLECT_R_81(M, data) REFLECT_R_80(M, data) M(80, data)
#define REFLECT_R_82(M, data) REFLECT_R_81(M, data) M(81, data)
#define REFLECT_R_83(M, data) REFLECT_R_82(M, data) M(82, data)
#define REFLECT_R_84(M, data) REFLECT_R_83(M, data) M(83, data)
#define REFLECT_R_85(M, data) REFLECT_R_84(M, data) M(84, data)
#define REFLECT_R_86(M, data) REFLECT_R_85(M, data) M(85, data)
#define REFLECT_R_87(M, data) REFLECT_R_86(M, data) M(86, data)
#define REFLECT_R_88(M, data) REFLECT_R_87(M, data) M(87, data)
#define REFLECT_R_89(M, data) REFLECT_R_88(M, data) M(88, data)
#define REFLECT_R_90(M, data) REFLECT_R_89(M, data) M(89, data)
#define REFLECT_R_91(M, data) REFLECT_R_90(M, data) M(90, data)
#define REFLECT_R_92(M, data) REFLECT_R_91(M, data) M(91, data)
#define REFLECT_R_93(M, data) REFLECT_R_92(M, data) M(92, data)
#define REFLECT_R_94(M, data) REFLECT_R_93(M, data) M(93, data)
#define REFLECT_R_95(M, data) REFLECT_R_94(M, data) M(94, data)
#define REFLECT_R_96(M, data) REFLECT_R_95(M, data) M(95, data)
#define REFLECT_R_97(M, data) REFLECT_R_96(M, data) M(96, data)
#define REFLECT_R_98(M, data) REFLECT_R_97(M, data) M(97, data)
#define REFLECT_R_99(M, data) REFLECT_R_98(M, data) M(98, data)
#define REFLECT_R_100(M, data) REFLECT_R_99(M, data) M(99, data)
#define REFLECT_R_101(M, data) REFLECT_R_100(M, data) M(100, data)
#define REFLECT_R_102(M, data) REFLECT_R_101(M, data) M(101, data)
#define REFLECT_R_103(M, data) REFLECT_R_102(M, data) M(102, data)
#define REFLECT_R_104(M, data) REFLECT_R_103(M, data) M(103, data)
#define REFLECT_R_105(M, data) REFLECT_R_104(M, data) M(104, data)
#define REFLECT_R_106(M, data) REFLECT_R_105(M, data) M(105, data)
#define REFLECT_R_107(M, data) REFLECT_R_106(M, data) M(106, data)
#define REFLECT_R_108(M, data) REFLECT_R_107(M, data) M(107, data)
#define REFLECT_R_109(M, data) REFLECT_R_108(M, data) M(108, data)
#define REFLECT_R_110(M, data) REFLECT_R_109(M, data) M(109, data)
#define REFLECT_R_111(M, data) REFLECT_R_110(M, data) M(110, data)
#define REFLECT_R_112(M, data) REFLECT_R_111(M, data) M(111, data)
#define REFLECT_R_113(M, data) REFLECT_R_112(M, data) M(112, data)
#define REFLECT_R_114(M, data) REFLECT_R_113(M, data) M(113, data)
#define REFLECT_R_115(M, data) REFLECT_R_114(M, data) M(114, data)
#define REFLECT_R_116(M, data) REFLECT_R_115(M, data) M(115, data)
#define REFLECT_R_117(M, data) REFLECT_R_116(M, data) M(116, data)
#define REFLECT_R_118(M, data) REFLECT_R_117(M, data) M(117, data)
#define REFLECT_R_119(M, data) REFLECT_R_118(M, data) M(118, data)
#define REFLECT_R_120(M, data) REFLECT_R_119(M, data) M(119, data)
#define REFLECT_R_121(M, data) REFLECT_R_120(M, data) M(120, data)
#define REFLECT_R_122(M, data) REFLECT_R_121(M, data) M(121, data)
#define REFLECT_R_123(M, data) REFLECT_R_122(M, data) M(122, data)
#define REFLECT_R_124(M, data) REFLECT_R_123(M, data) M(123, data)
#define REFLECT_R_125(M, data) REFLECT_R_124(M, data) M(124, data)
#define REFLECT_R_126(M, data) REFLECT_R_125(M, data) M(125, data)
#define REFLECT_R_127(M, data) REFLECT_R_126(M, data) M(126, data)
#define REFLECT_R_128(M, data) REFLECT_R_127(M, data) M(127, data)
#define REFLECT_R_129(M, data) REFLECT_R_128(M, data) M(128, data)
#define REFLECT_R_130(M, data) REFLECT_R_129(M, data) M(129, data)
#define REFLECT_R_131(M, data) REFLECT_R_130(M, data) M(130, data)
#define REFLECT_R_132(M, data) REFLECT_R_131(M, data) M(131, data)
#define REFLECT_R_133(M, data) REFLECT_R_132(M, data) M(132, data)
#define REFLECT_R_134(M, data) REFLECT_R_133(M, data) M(133, data)
#define REFLECT_R_135(M, data) REFLECT_R_134(M, data) M(134, data)
#define REFLECT_R_136(M, data) REFLECT_R_135(M, data) M(135, data)
#define REFLECT_R_137(M, data) REFLECT_R_136(M, data) M(136, data)
#define REFLECT_R_138(M, data) REFLECT_R_137(M, data) M(137, data)
#define REFLECT_R_139(M, data) REFLECT_R_138(M, data) M(138, data)
#define REFLECT_R_140(M, data) REFLECT_R_139(M, data) M(139, data)
#define REFLECT_R_141(M, data) REFLECT_R_140(M, data) M(140, data)
#define REFLECT_R_142(M, data) REFLECT_R_141(M, data) M(141, data)
#define REFLECT_R_143(M, data) REFLECT_R_142(M, data) M(142, data)
#define REFLECT_R_144(M, data) REFLECT_R_143(M, data) M(143, data)
#define REFLECT_R_145(M, data) REFLECT_R_144(M, data) M(144, data)
#define REFLECT_R_146(M, data) REFLECT_R_145(M, data) M(145, data)
#define REFLECT_R_147(M, data) REFLECT_R_146(M, data) M(146, data)
#define REFLECT_R_148(M, data) REFLECT_R_147(M, data) M(147, data)
#define REFLECT_R_149(M, data) REFLECT_R_148(M, data) M(148, data)
#define REFLECT_R_150(M, data) REFLECT_R_149(M, data) M(149, data)
#define REFLECT_R_151(M, data) REFLECT_R_150(M, data) M(150, data)
#define REFLECT_R_152(M, data) REFLECT_R_151(M, data) M(151, data)
#define REFLECT_R_153(M, data) REFLECT_R_152(M, data) M(152, data)
#define REFLECT_R_154(M, data) REFLECT_R_153(M, data) M(153, data)
#define REFLECT_R_155(M, data) REFLECT_R_154(M, data) M(154, data)
#define REFLECT_R_156(M, data) REFLECT_R_155(M, data) M(155, data)
#define REFLECT_R_157(M, data) REFLECT_R_156(M, data) M(156, data)
#define REFLECT_R_158(M, data) REFLECT_R_157(M, data) M(157, data)
#define REFLECT_R_159(M, data) REFLECT_R_158(M, data) M(158, data)
#define REFLECT_R_160(M, data) REFLECT_R_159(M, data) M(159, data)
#define REFLECT_R_161(M, data) REFLECT_R_160(M, data) M(160, data)
#define REFLECT_R_162(M, data) REFLECT_R_161(M, data) M(161, data)
#define REFLECT_R_163(M, data) REFLECT_R_162(M, data) M(162, data)
#define REFLECT_R_164(M, data) REFLECT_R_163(M, data) M(163, data)
#define REFLECT_R_165(M, data) REFLECT_R_164(M, data) M(164, data)
#define REFLECT_R_166(M, data) REFLECT_R_165(M, data) M(165, data)
#define REFLECT_R_167(M, data) REFLECT_R_166(M, data) M(166, data)
#define REFLECT_R_168(M, data) REFLECT_R_167(M, data) M(167, data)
#define REFLECT_R_169(M, data) REFLECT_R_168(M, data) M(168, data)
#define REFLECT_R_170(M, data) REFLECT_R_169(M, data) M(169, data)
#define REFLECT_R_171(M, data) REFLECT_R_170(M, data) M(170, data)
#define REFLECT_R_172(M, data) REFLECT_R_171(M, data) M(171, data)
#define REFLECT_R_173(M, data) REFLECT_R_172(M, data) M(172, data)
#define REFLECT_R_174(M, data) REFLECT_R_173(M, data) M(173, data)
#define REFLECT_R_175(M, data) REFLECT_R_174(M, data) M(174, data)
#define REFLECT_R_176(M, data) REFLECT_R_175(M, data) M(175, data)
#define REFLECT_R_177(M, data) REFLECT_R_176(M, data) M(176, data)
#define REFLECT_R_178(M, data) REFLECT_R_177(M, data) M(177, data)
#define REFLECT_R_179(M, data) REFLECT_R_178(M, data) M(178, data)
#define REFLECT_R_180(M, data) REFLECT_R_179(M, data) M(179, data)
#define REFLECT_R_181(M, data) REFLECT_R_180(M, data) M(180, data)
#define REFLECT_R_182(M, data) REFLECT_R_181(M, data) M(181, data)
#define REFLECT_R_183(M, data) REFLECT_R_182(M, data) M(182, data)
#define REFLECT_R_184(M, data) REFLECT_R_183(M, data) M(183, data)
#define REFLECT_R_185(M, data) REFLECT_R_184(M, data) M(184, data)
#define REFLECT_R_186(M, data) REFLECT_R_185(M, data) M(185, data)
#define REFLECT_R_187(M, data) REFLECT_R_186(M, data) M(186, data)
#define REFLECT_R_188(M, data) REFLECT_R_187(M, data) M(187, data)
#define REFLECT_R_189(M, data) REFLECT_R_188(M, data) M(188, data)
#define REFLECT_R_190(M, data) REFLECT_R_189(M, data) M(189, data)
#define REFLECT_R_191(M, data) REFLECT_R_190(M, data) M(190, data)
#define REFLECT_R_192(M, data) REFLECT_R_191(M, data) M(191, data)
#define REFLECT_R_193(M, data) REFLECT_R_192(M, data) M(192, data)
#define REFLECT_R_194(M, data) REFLECT_R_193(M, data) M(193, data)
#define REFLECT_R_195(M, data) REFLECT_R_194(M, data) M(194, data)
#define REFLECT_R_196(M, data) REFLECT_R_195(M, data) M(195, data)
#define REFLECT_R_197(M, data) REFLECT_R_196(M, data) M(196, data)
#define REFLECT_R_198(M, data) REFLECT_R_197(M, data) M(197, data)
#define REFLECT_R_199(M, data) REFLECT_R_198(M, data) M(198, data)
#define REFLECT_R_200(M, data) REFLECT_R_199(M, data) M(199, data)
#define REFLECT_R_201(M, data) REFLECT_R_200(M, data) M(200, data)
#define REFLECT_R_202(M, data) REFLECT_R_201(M, data) M(201, data)
#define REFLECT_R_203(M, data) REFLECT_R_202(M, data) M(202, data)
#define REFLECT_R_204(M, data) REFLECT_R_203(M, data) M(203, data)
#define REFLECT_R_205(M, data) REFLECT_R_204(M, data) M(204, data)
#define REFLECT_R_206(M, data) REFLECT_R_205(M, data) M(205, data)
#define REFLECT_R_207(M, data) REFLECT_R_206(M, data) M(206, data)
#define REFLECT_R_208(M, data) REFLECT_R_207(M, data) M(207, data)
#define REFLECT_R_209(M, data) REFLECT_R_208(M, data) M(208, data)
#define REFLECT_R_210(M, data) REFLECT_R_209(M, data) M(209, data)
#define REFLECT_R_211(M, data) REFLECT_R_210(M, data) M(210, data)
#define REFLECT_R_212(M, data) REFLECT_R_211(M, data) M(211, data)
#define REFLECT_R_213(M, data) REFLECT_R_212(M, data) M(212, data)
#define REFLECT_R_214(M, data) REFLECT_R_213(M, data) M(213, data)
#define REFLECT_R_215(M, data) REFLECT_R_214(M, data) M(214, data)
#define REFLECT_R_216(M, data) REFLECT_R_215(M, data) M(215, data)
#define REFLECT_R_217(M, data) REFLECT_R_216(M, data) M(216, data)
#define REFLECT_R_218(M, data) REFLECT_R_217(M, data) M(217, data)
#define REFLECT_R_219(M, data) REFLECT_R_218(M, data) M(218, data)
#define REFLECT_R_220(M, data) REFLECT_R_219(M, data) M(219, data)
#define REFLECT_R_221(M, data) REFLECT_R_220(M, data) M(220, data)
#define REFLECT_R_222(M, data) REFLECT_R_221(M, data) M(221, data)
#define REFLECT_R_223(M, data) REFLECT_R_222(M, data) M(222, data)
#define REFLECT_R_224(M, data) REFLECT_R_223(M, data) M(223, data)
#define REFLECT_R_225(M, data) REFLECT_R_224(M, data) M(224, data)
#define REFLECT_R_226(M, data) REFLECT_R_225(M, data) M(225, data)
#define REFLECT_R_227(M, data) REFLECT_R_226(M, data) M(226, data)
#define REFLECT_R_228(M, data) REFLECT_R_227(M, data) M(227, data)
#define REFLECT_R_229(M, data) REFLECT_R_228(M, data) M(228, data)
#define REFLECT_R_230(M, data) REFLECT_R_229(M, data) M(229, data)
#define REFLECT_R_231(M, data) REFLECT_R_230(M, data) M(230, data)
#define REFLECT_R_232(M, data) REFLECT_R_231(M, data) M(231, data)
#define REFLECT_R_233(M, data) REFLECT_R_232(M, data) M(232, data)
#define REFLECT_R_234(M, data) REFLECT_R_233(M, data) M(233, data)
#define REFLECT_R_235(M, data) REFLECT_R_234(M, data) M(234, data)
#define REFLECT_R_236(M, data) REFLECT_R_235(M, data) M(235, data)
#define REFLECT_R_237(M, data) REFLECT_R_236(M, data) M(236, data)
#define REFLECT_R_238(M, data) REFLECT_R_237(M, data) M(237, data)
#define REFLECT_R_239(M, data) REFLECT_R_238(M, data) M(238, data)
#define REFLECT_R_240(M, data) REFLECT_R_239(M, data) M(239, data)
#define REFLECT_R_241(M, data) REFLECT_R_240(M, data) M(240, data)
#define REFLECT_R_242(M, data) REFLECT_R_241(M, data) M(241, data)
#define REFLECT_R_243(M, data) REFLECT_R_242(M, data) M(242, data)
#define REFLECT_R_244(M, data) REFLECT_R_243(M, data) M(243, data)
#define REFLECT_R_245(M, data) REFLECT_R_244(M, data) M(244, data)
#define REFLECT_R_246(M, data) REFLECT_R_245(M, data) M(245, data)
#define REFLECT_R_247(M, data) REFLECT_R_246(M, data) M(246, data)
#define REFLECT_R_248(M, data) REFLECT_R_247(M, data) M(247, data)
#define REFLECT_R_249(M, data) REFLECT_R_248(M, data) M(248, data)
#define REFLECT_R_250(M, data) REFLECT_R_249(M, data) M(249, data)
#define REFLECT_R_251(M, data) REFLECT_R_250(M, data) M(250, data)
#define REFLECT_R_252(M, data) REFLECT_R_251(M, data) M(251, data)
#define REFLECT_R_253(M, data) REFLECT_R_252(M, data) M(252, data)
#define REFLECT_R_254(M, data) REFLECT_R_253(M, data) M(253, data)
#define REFLECT_R_255(M, data) REFLECT_R_254(M, data) M(254, data)
#define REFLECT_R_256(M, data) REFLECT_R_255(M, data) M(255, data)

// === REFLECT_ENUM: 生成 0..N-1 逗号分隔序列 ===
#define REFLECT_ENUM(n, M, data) REFLECT_CAT(REFLECT_E_, n)(M, data)
#define REFLECT_E_0(M, data)
#define REFLECT_E_1(M, data) M(0, data)
#define REFLECT_E_2(M, data) REFLECT_E_1(M, data), M(1, data)
#define REFLECT_E_3(M, data) REFLECT_E_2(M, data), M(2, data)
#define REFLECT_E_4(M, data) REFLECT_E_3(M, data), M(3, data)
#define REFLECT_E_5(M, data) REFLECT_E_4(M, data), M(4, data)
#define REFLECT_E_6(M, data) REFLECT_E_5(M, data), M(5, data)
#define REFLECT_E_7(M, data) REFLECT_E_6(M, data), M(6, data)
#define REFLECT_E_8(M, data) REFLECT_E_7(M, data), M(7, data)
#define REFLECT_E_9(M, data) REFLECT_E_8(M, data), M(8, data)
#define REFLECT_E_10(M, data) REFLECT_E_9(M, data), M(9, data)
#define REFLECT_E_11(M, data) REFLECT_E_10(M, data), M(10, data)
#define REFLECT_E_12(M, data) REFLECT_E_11(M, data), M(11, data)
#define REFLECT_E_13(M, data) REFLECT_E_12(M, data), M(12, data)
#define REFLECT_E_14(M, data) REFLECT_E_13(M, data), M(13, data)
#define REFLECT_E_15(M, data) REFLECT_E_14(M, data), M(14, data)
#define REFLECT_E_16(M, data) REFLECT_E_15(M, data), M(15, data)
#define REFLECT_E_17(M, data) REFLECT_E_16(M, data), M(16, data)
#define REFLECT_E_18(M, data) REFLECT_E_17(M, data), M(17, data)
#define REFLECT_E_19(M, data) REFLECT_E_18(M, data), M(18, data)
#define REFLECT_E_20(M, data) REFLECT_E_19(M, data), M(19, data)
#define REFLECT_E_21(M, data) REFLECT_E_20(M, data), M(20, data)
#define REFLECT_E_22(M, data) REFLECT_E_21(M, data), M(21, data)
#define REFLECT_E_23(M, data) REFLECT_E_22(M, data), M(22, data)
#define REFLECT_E_24(M, data) REFLECT_E_23(M, data), M(23, data)
#define REFLECT_E_25(M, data) REFLECT_E_24(M, data), M(24, data)
#define REFLECT_E_26(M, data) REFLECT_E_25(M, data), M(25, data)
#define REFLECT_E_27(M, data) REFLECT_E_26(M, data), M(26, data)
#define REFLECT_E_28(M, data) REFLECT_E_27(M, data), M(27, data)
#define REFLECT_E_29(M, data) REFLECT_E_28(M, data), M(28, data)
#define REFLECT_E_30(M, data) REFLECT_E_29(M, data), M(29, data)
#define REFLECT_E_31(M, data) REFLECT_E_30(M, data), M(30, data)
#define REFLECT_E_32(M, data) REFLECT_E_31(M, data), M(31, data)
#define REFLECT_E_33(M, data) REFLECT_E_32(M, data), M(32, data)
#define REFLECT_E_34(M, data) REFLECT_E_33(M, data), M(33, data)
#define REFLECT_E_35(M, data) REFLECT_E_34(M, data), M(34, data)
#define REFLECT_E_36(M, data) REFLECT_E_35(M, data), M(35, data)
#define REFLECT_E_37(M, data) REFLECT_E_36(M, data), M(36, data)
#define REFLECT_E_38(M, data) REFLECT_E_37(M, data), M(37, data)
#define REFLECT_E_39(M, data) REFLECT_E_38(M, data), M(38, data)
#define REFLECT_E_40(M, data) REFLECT_E_39(M, data), M(39, data)
#define REFLECT_E_41(M, data) REFLECT_E_40(M, data), M(40, data)
#define REFLECT_E_42(M, data) REFLECT_E_41(M, data), M(41, data)
#define REFLECT_E_43(M, data) REFLECT_E_42(M, data), M(42, data)
#define REFLECT_E_44(M, data) REFLECT_E_43(M, data), M(43, data)
#define REFLECT_E_45(M, data) REFLECT_E_44(M, data), M(44, data)
#define REFLECT_E_46(M, data) REFLECT_E_45(M, data), M(45, data)
#define REFLECT_E_47(M, data) REFLECT_E_46(M, data), M(46, data)
#define REFLECT_E_48(M, data) REFLECT_E_47(M, data), M(47, data)
#define REFLECT_E_49(M, data) REFLECT_E_48(M, data), M(48, data)
#define REFLECT_E_50(M, data) REFLECT_E_49(M, data), M(49, data)
#define REFLECT_E_51(M, data) REFLECT_E_50(M, data), M(50, data)
#define REFLECT_E_52(M, data) REFLECT_E_51(M, data), M(51, data)
#define REFLECT_E_53(M, data) REFLECT_E_52(M, data), M(52, data)
#define REFLECT_E_54(M, data) REFLECT_E_53(M, data), M(53, data)
#define REFLECT_E_55(M, data) REFLECT_E_54(M, data), M(54, data)
#define REFLECT_E_56(M, data) REFLECT_E_55(M, data), M(55, data)
#define REFLECT_E_57(M, data) REFLECT_E_56(M, data), M(56, data)
#define REFLECT_E_58(M, data) REFLECT_E_57(M, data), M(57, data)
#define REFLECT_E_59(M, data) REFLECT_E_58(M, data), M(58, data)
#define REFLECT_E_60(M, data) REFLECT_E_59(M, data), M(59, data)
#define REFLECT_E_61(M, data) REFLECT_E_60(M, data), M(60, data)
#define REFLECT_E_62(M, data) REFLECT_E_61(M, data), M(61, data)
#define REFLECT_E_63(M, data) REFLECT_E_62(M, data), M(62, data)
#define REFLECT_E_64(M, data) REFLECT_E_63(M, data), M(63, data)
#define REFLECT_E_65(M, data) REFLECT_E_64(M, data), M(64, data)
#define REFLECT_E_66(M, data) REFLECT_E_65(M, data), M(65, data)
#define REFLECT_E_67(M, data) REFLECT_E_66(M, data), M(66, data)
#define REFLECT_E_68(M, data) REFLECT_E_67(M, data), M(67, data)
#define REFLECT_E_69(M, data) REFLECT_E_68(M, data), M(68, data)
#define REFLECT_E_70(M, data) REFLECT_E_69(M, data), M(69, data)
#define REFLECT_E_71(M, data) REFLECT_E_70(M, data), M(70, data)
#define REFLECT_E_72(M, data) REFLECT_E_71(M, data), M(71, data)
#define REFLECT_E_73(M, data) REFLECT_E_72(M, data), M(72, data)
#define REFLECT_E_74(M, data) REFLECT_E_73(M, data), M(73, data)
#define REFLECT_E_75(M, data) REFLECT_E_74(M, data), M(74, data)
#define REFLECT_E_76(M, data) REFLECT_E_75(M, data), M(75, data)
#define REFLECT_E_77(M, data) REFLECT_E_76(M, data), M(76, data)
#define REFLECT_E_78(M, data) REFLECT_E_77(M, data), M(77, data)
#define REFLECT_E_79(M, data) REFLECT_E_78(M, data), M(78, data)
#define REFLECT_E_80(M, data) REFLECT_E_79(M, data), M(79, data)
#define REFLECT_E_81(M, data) REFLECT_E_80(M, data), M(80, data)
#define REFLECT_E_82(M, data) REFLECT_E_81(M, data), M(81, data)
#define REFLECT_E_83(M, data) REFLECT_E_82(M, data), M(82, data)
#define REFLECT_E_84(M, data) REFLECT_E_83(M, data), M(83, data)
#define REFLECT_E_85(M, data) REFLECT_E_84(M, data), M(84, data)
#define REFLECT_E_86(M, data) REFLECT_E_85(M, data), M(85, data)
#define REFLECT_E_87(M, data) REFLECT_E_86(M, data), M(86, data)
#define REFLECT_E_88(M, data) REFLECT_E_87(M, data), M(87, data)
#define REFLECT_E_89(M, data) REFLECT_E_88(M, data), M(88, data)
#define REFLECT_E_90(M, data) REFLECT_E_89(M, data), M(89, data)
#define REFLECT_E_91(M, data) REFLECT_E_90(M, data), M(90, data)
#define REFLECT_E_92(M, data) REFLECT_E_91(M, data), M(91, data)
#define REFLECT_E_93(M, data) REFLECT_E_92(M, data), M(92, data)
#define REFLECT_E_94(M, data) REFLECT_E_93(M, data), M(93, data)
#define REFLECT_E_95(M, data) REFLECT_E_94(M, data), M(94, data)
#define REFLECT_E_96(M, data) REFLECT_E_95(M, data), M(95, data)
#define REFLECT_E_97(M, data) REFLECT_E_96(M, data), M(96, data)
#define REFLECT_E_98(M, data) REFLECT_E_97(M, data), M(97, data)
#define REFLECT_E_99(M, data) REFLECT_E_98(M, data), M(98, data)
#define REFLECT_E_100(M, data) REFLECT_E_99(M, data), M(99, data)
#define REFLECT_E_101(M, data) REFLECT_E_100(M, data), M(100, data)
#define REFLECT_E_102(M, data) REFLECT_E_101(M, data), M(101, data)
#define REFLECT_E_103(M, data) REFLECT_E_102(M, data), M(102, data)
#define REFLECT_E_104(M, data) REFLECT_E_103(M, data), M(103, data)
#define REFLECT_E_105(M, data) REFLECT_E_104(M, data), M(104, data)
#define REFLECT_E_106(M, data) REFLECT_E_105(M, data), M(105, data)
#define REFLECT_E_107(M, data) REFLECT_E_106(M, data), M(106, data)
#define REFLECT_E_108(M, data) REFLECT_E_107(M, data), M(107, data)
#define REFLECT_E_109(M, data) REFLECT_E_108(M, data), M(108, data)
#define REFLECT_E_110(M, data) REFLECT_E_109(M, data), M(109, data)
#define REFLECT_E_111(M, data) REFLECT_E_110(M, data), M(110, data)
#define REFLECT_E_112(M, data) REFLECT_E_111(M, data), M(111, data)
#define REFLECT_E_113(M, data) REFLECT_E_112(M, data), M(112, data)
#define REFLECT_E_114(M, data) REFLECT_E_113(M, data), M(113, data)
#define REFLECT_E_115(M, data) REFLECT_E_114(M, data), M(114, data)
#define REFLECT_E_116(M, data) REFLECT_E_115(M, data), M(115, data)
#define REFLECT_E_117(M, data) REFLECT_E_116(M, data), M(116, data)
#define REFLECT_E_118(M, data) REFLECT_E_117(M, data), M(117, data)
#define REFLECT_E_119(M, data) REFLECT_E_118(M, data), M(118, data)
#define REFLECT_E_120(M, data) REFLECT_E_119(M, data), M(119, data)
#define REFLECT_E_121(M, data) REFLECT_E_120(M, data), M(120, data)
#define REFLECT_E_122(M, data) REFLECT_E_121(M, data), M(121, data)
#define REFLECT_E_123(M, data) REFLECT_E_122(M, data), M(122, data)
#define REFLECT_E_124(M, data) REFLECT_E_123(M, data), M(123, data)
#define REFLECT_E_125(M, data) REFLECT_E_124(M, data), M(124, data)
#define REFLECT_E_126(M, data) REFLECT_E_125(M, data), M(125, data)
#define REFLECT_E_127(M, data) REFLECT_E_126(M, data), M(126, data)
#define REFLECT_E_128(M, data) REFLECT_E_127(M, data), M(127, data)
#define REFLECT_E_129(M, data) REFLECT_E_128(M, data), M(128, data)
#define REFLECT_E_130(M, data) REFLECT_E_129(M, data), M(129, data)
#define REFLECT_E_131(M, data) REFLECT_E_130(M, data), M(130, data)
#define REFLECT_E_132(M, data) REFLECT_E_131(M, data), M(131, data)
#define REFLECT_E_133(M, data) REFLECT_E_132(M, data), M(132, data)
#define REFLECT_E_134(M, data) REFLECT_E_133(M, data), M(133, data)
#define REFLECT_E_135(M, data) REFLECT_E_134(M, data), M(134, data)
#define REFLECT_E_136(M, data) REFLECT_E_135(M, data), M(135, data)
#define REFLECT_E_137(M, data) REFLECT_E_136(M, data), M(136, data)
#define REFLECT_E_138(M, data) REFLECT_E_137(M, data), M(137, data)
#define REFLECT_E_139(M, data) REFLECT_E_138(M, data), M(138, data)
#define REFLECT_E_140(M, data) REFLECT_E_139(M, data), M(139, data)
#define REFLECT_E_141(M, data) REFLECT_E_140(M, data), M(140, data)
#define REFLECT_E_142(M, data) REFLECT_E_141(M, data), M(141, data)
#define REFLECT_E_143(M, data) REFLECT_E_142(M, data), M(142, data)
#define REFLECT_E_144(M, data) REFLECT_E_143(M, data), M(143, data)
#define REFLECT_E_145(M, data) REFLECT_E_144(M, data), M(144, data)
#define REFLECT_E_146(M, data) REFLECT_E_145(M, data), M(145, data)
#define REFLECT_E_147(M, data) REFLECT_E_146(M, data), M(146, data)
#define REFLECT_E_148(M, data) REFLECT_E_147(M, data), M(147, data)
#define REFLECT_E_149(M, data) REFLECT_E_148(M, data), M(148, data)
#define REFLECT_E_150(M, data) REFLECT_E_149(M, data), M(149, data)
#define REFLECT_E_151(M, data) REFLECT_E_150(M, data), M(150, data)
#define REFLECT_E_152(M, data) REFLECT_E_151(M, data), M(151, data)
#define REFLECT_E_153(M, data) REFLECT_E_152(M, data), M(152, data)
#define REFLECT_E_154(M, data) REFLECT_E_153(M, data), M(153, data)
#define REFLECT_E_155(M, data) REFLECT_E_154(M, data), M(154, data)
#define REFLECT_E_156(M, data) REFLECT_E_155(M, data), M(155, data)
#define REFLECT_E_157(M, data) REFLECT_E_156(M, data), M(156, data)
#define REFLECT_E_158(M, data) REFLECT_E_157(M, data), M(157, data)
#define REFLECT_E_159(M, data) REFLECT_E_158(M, data), M(158, data)
#define REFLECT_E_160(M, data) REFLECT_E_159(M, data), M(159, data)
#define REFLECT_E_161(M, data) REFLECT_E_160(M, data), M(160, data)
#define REFLECT_E_162(M, data) REFLECT_E_161(M, data), M(161, data)
#define REFLECT_E_163(M, data) REFLECT_E_162(M, data), M(162, data)
#define REFLECT_E_164(M, data) REFLECT_E_163(M, data), M(163, data)
#define REFLECT_E_165(M, data) REFLECT_E_164(M, data), M(164, data)
#define REFLECT_E_166(M, data) REFLECT_E_165(M, data), M(165, data)
#define REFLECT_E_167(M, data) REFLECT_E_166(M, data), M(166, data)
#define REFLECT_E_168(M, data) REFLECT_E_167(M, data), M(167, data)
#define REFLECT_E_169(M, data) REFLECT_E_168(M, data), M(168, data)
#define REFLECT_E_170(M, data) REFLECT_E_169(M, data), M(169, data)
#define REFLECT_E_171(M, data) REFLECT_E_170(M, data), M(170, data)
#define REFLECT_E_172(M, data) REFLECT_E_171(M, data), M(171, data)
#define REFLECT_E_173(M, data) REFLECT_E_172(M, data), M(172, data)
#define REFLECT_E_174(M, data) REFLECT_E_173(M, data), M(173, data)
#define REFLECT_E_175(M, data) REFLECT_E_174(M, data), M(174, data)
#define REFLECT_E_176(M, data) REFLECT_E_175(M, data), M(175, data)
#define REFLECT_E_177(M, data) REFLECT_E_176(M, data), M(176, data)
#define REFLECT_E_178(M, data) REFLECT_E_177(M, data), M(177, data)
#define REFLECT_E_179(M, data) REFLECT_E_178(M, data), M(178, data)
#define REFLECT_E_180(M, data) REFLECT_E_179(M, data), M(179, data)
#define REFLECT_E_181(M, data) REFLECT_E_180(M, data), M(180, data)
#define REFLECT_E_182(M, data) REFLECT_E_181(M, data), M(181, data)
#define REFLECT_E_183(M, data) REFLECT_E_182(M, data), M(182, data)
#define REFLECT_E_184(M, data) REFLECT_E_183(M, data), M(183, data)
#define REFLECT_E_185(M, data) REFLECT_E_184(M, data), M(184, data)
#define REFLECT_E_186(M, data) REFLECT_E_185(M, data), M(185, data)
#define REFLECT_E_187(M, data) REFLECT_E_186(M, data), M(186, data)
#define REFLECT_E_188(M, data) REFLECT_E_187(M, data), M(187, data)
#define REFLECT_E_189(M, data) REFLECT_E_188(M, data), M(188, data)
#define REFLECT_E_190(M, data) REFLECT_E_189(M, data), M(189, data)
#define REFLECT_E_191(M, data) REFLECT_E_190(M, data), M(190, data)
#define REFLECT_E_192(M, data) REFLECT_E_191(M, data), M(191, data)
#define REFLECT_E_193(M, data) REFLECT_E_192(M, data), M(192, data)
#define REFLECT_E_194(M, data) REFLECT_E_193(M, data), M(193, data)
#define REFLECT_E_195(M, data) REFLECT_E_194(M, data), M(194, data)
#define REFLECT_E_196(M, data) REFLECT_E_195(M, data), M(195, data)
#define REFLECT_E_197(M, data) REFLECT_E_196(M, data), M(196, data)
#define REFLECT_E_198(M, data) REFLECT_E_197(M, data), M(197, data)
#define REFLECT_E_199(M, data) REFLECT_E_198(M, data), M(198, data)
#define REFLECT_E_200(M, data) REFLECT_E_199(M, data), M(199, data)
#define REFLECT_E_201(M, data) REFLECT_E_200(M, data), M(200, data)
#define REFLECT_E_202(M, data) REFLECT_E_201(M, data), M(201, data)
#define REFLECT_E_203(M, data) REFLECT_E_202(M, data), M(202, data)
#define REFLECT_E_204(M, data) REFLECT_E_203(M, data), M(203, data)
#define REFLECT_E_205(M, data) REFLECT_E_204(M, data), M(204, data)
#define REFLECT_E_206(M, data) REFLECT_E_205(M, data), M(205, data)
#define REFLECT_E_207(M, data) REFLECT_E_206(M, data), M(206, data)
#define REFLECT_E_208(M, data) REFLECT_E_207(M, data), M(207, data)
#define REFLECT_E_209(M, data) REFLECT_E_208(M, data), M(208, data)
#define REFLECT_E_210(M, data) REFLECT_E_209(M, data), M(209, data)
#define REFLECT_E_211(M, data) REFLECT_E_210(M, data), M(210, data)
#define REFLECT_E_212(M, data) REFLECT_E_211(M, data), M(211, data)
#define REFLECT_E_213(M, data) REFLECT_E_212(M, data), M(212, data)
#define REFLECT_E_214(M, data) REFLECT_E_213(M, data), M(213, data)
#define REFLECT_E_215(M, data) REFLECT_E_214(M, data), M(214, data)
#define REFLECT_E_216(M, data) REFLECT_E_215(M, data), M(215, data)
#define REFLECT_E_217(M, data) REFLECT_E_216(M, data), M(216, data)
#define REFLECT_E_218(M, data) REFLECT_E_217(M, data), M(217, data)
#define REFLECT_E_219(M, data) REFLECT_E_218(M, data), M(218, data)
#define REFLECT_E_220(M, data) REFLECT_E_219(M, data), M(219, data)
#define REFLECT_E_221(M, data) REFLECT_E_220(M, data), M(220, data)
#define REFLECT_E_222(M, data) REFLECT_E_221(M, data), M(221, data)
#define REFLECT_E_223(M, data) REFLECT_E_222(M, data), M(222, data)
#define REFLECT_E_224(M, data) REFLECT_E_223(M, data), M(223, data)
#define REFLECT_E_225(M, data) REFLECT_E_224(M, data), M(224, data)
#define REFLECT_E_226(M, data) REFLECT_E_225(M, data), M(225, data)
#define REFLECT_E_227(M, data) REFLECT_E_226(M, data), M(226, data)
#define REFLECT_E_228(M, data) REFLECT_E_227(M, data), M(227, data)
#define REFLECT_E_229(M, data) REFLECT_E_228(M, data), M(228, data)
#define REFLECT_E_230(M, data) REFLECT_E_229(M, data), M(229, data)
#define REFLECT_E_231(M, data) REFLECT_E_230(M, data), M(230, data)
#define REFLECT_E_232(M, data) REFLECT_E_231(M, data), M(231, data)
#define REFLECT_E_233(M, data) REFLECT_E_232(M, data), M(232, data)
#define REFLECT_E_234(M, data) REFLECT_E_233(M, data), M(233, data)
#define REFLECT_E_235(M, data) REFLECT_E_234(M, data), M(234, data)
#define REFLECT_E_236(M, data) REFLECT_E_235(M, data), M(235, data)
#define REFLECT_E_237(M, data) REFLECT_E_236(M, data), M(236, data)
#define REFLECT_E_238(M, data) REFLECT_E_237(M, data), M(237, data)
#define REFLECT_E_239(M, data) REFLECT_E_238(M, data), M(238, data)
#define REFLECT_E_240(M, data) REFLECT_E_239(M, data), M(239, data)
#define REFLECT_E_241(M, data) REFLECT_E_240(M, data), M(240, data)
#define REFLECT_E_242(M, data) REFLECT_E_241(M, data), M(241, data)
#define REFLECT_E_243(M, data) REFLECT_E_242(M, data), M(242, data)
#define REFLECT_E_244(M, data) REFLECT_E_243(M, data), M(243, data)
#define REFLECT_E_245(M, data) REFLECT_E_244(M, data), M(244, data)
#define REFLECT_E_246(M, data) REFLECT_E_245(M, data), M(245, data)
#define REFLECT_E_247(M, data) REFLECT_E_246(M, data), M(246, data)
#define REFLECT_E_248(M, data) REFLECT_E_247(M, data), M(247, data)
#define REFLECT_E_249(M, data) REFLECT_E_248(M, data), M(248, data)
#define REFLECT_E_250(M, data) REFLECT_E_249(M, data), M(249, data)
#define REFLECT_E_251(M, data) REFLECT_E_250(M, data), M(250, data)
#define REFLECT_E_252(M, data) REFLECT_E_251(M, data), M(251, data)
#define REFLECT_E_253(M, data) REFLECT_E_252(M, data), M(252, data)
#define REFLECT_E_254(M, data) REFLECT_E_253(M, data), M(253, data)
#define REFLECT_E_255(M, data) REFLECT_E_254(M, data), M(254, data)
#define REFLECT_E_256(M, data) REFLECT_E_255(M, data), M(255, data)

// === REFLECT_REPEAT1: 生成 1..N 无逗号序列 ===
#define REFLECT_REPEAT1(n, M, data) REFLECT_CAT(REFLECT_R1_, n)(M, data)
#define REFLECT_R1_0(M, data)
#define REFLECT_R1_1(M, data) REFLECT_R1_0(M, data) M(1, data)
#define REFLECT_R1_2(M, data) REFLECT_R1_1(M, data) M(2, data)
#define REFLECT_R1_3(M, data) REFLECT_R1_2(M, data) M(3, data)
#define REFLECT_R1_4(M, data) REFLECT_R1_3(M, data) M(4, data)
#define REFLECT_R1_5(M, data) REFLECT_R1_4(M, data) M(5, data)
#define REFLECT_R1_6(M, data) REFLECT_R1_5(M, data) M(6, data)
#define REFLECT_R1_7(M, data) REFLECT_R1_6(M, data) M(7, data)
#define REFLECT_R1_8(M, data) REFLECT_R1_7(M, data) M(8, data)
#define REFLECT_R1_9(M, data) REFLECT_R1_8(M, data) M(9, data)
#define REFLECT_R1_10(M, data) REFLECT_R1_9(M, data) M(10, data)
#define REFLECT_R1_11(M, data) REFLECT_R1_10(M, data) M(11, data)
#define REFLECT_R1_12(M, data) REFLECT_R1_11(M, data) M(12, data)
#define REFLECT_R1_13(M, data) REFLECT_R1_12(M, data) M(13, data)
#define REFLECT_R1_14(M, data) REFLECT_R1_13(M, data) M(14, data)
#define REFLECT_R1_15(M, data) REFLECT_R1_14(M, data) M(15, data)
#define REFLECT_R1_16(M, data) REFLECT_R1_15(M, data) M(16, data)
#define REFLECT_R1_17(M, data) REFLECT_R1_16(M, data) M(17, data)
#define REFLECT_R1_18(M, data) REFLECT_R1_17(M, data) M(18, data)
#define REFLECT_R1_19(M, data) REFLECT_R1_18(M, data) M(19, data)
#define REFLECT_R1_20(M, data) REFLECT_R1_19(M, data) M(20, data)
#define REFLECT_R1_21(M, data) REFLECT_R1_20(M, data) M(21, data)
#define REFLECT_R1_22(M, data) REFLECT_R1_21(M, data) M(22, data)
#define REFLECT_R1_23(M, data) REFLECT_R1_22(M, data) M(23, data)
#define REFLECT_R1_24(M, data) REFLECT_R1_23(M, data) M(24, data)
#define REFLECT_R1_25(M, data) REFLECT_R1_24(M, data) M(25, data)
#define REFLECT_R1_26(M, data) REFLECT_R1_25(M, data) M(26, data)
#define REFLECT_R1_27(M, data) REFLECT_R1_26(M, data) M(27, data)
#define REFLECT_R1_28(M, data) REFLECT_R1_27(M, data) M(28, data)
#define REFLECT_R1_29(M, data) REFLECT_R1_28(M, data) M(29, data)
#define REFLECT_R1_30(M, data) REFLECT_R1_29(M, data) M(30, data)
#define REFLECT_R1_31(M, data) REFLECT_R1_30(M, data) M(31, data)
#define REFLECT_R1_32(M, data) REFLECT_R1_31(M, data) M(32, data)
#define REFLECT_R1_33(M, data) REFLECT_R1_32(M, data) M(33, data)
#define REFLECT_R1_34(M, data) REFLECT_R1_33(M, data) M(34, data)
#define REFLECT_R1_35(M, data) REFLECT_R1_34(M, data) M(35, data)
#define REFLECT_R1_36(M, data) REFLECT_R1_35(M, data) M(36, data)
#define REFLECT_R1_37(M, data) REFLECT_R1_36(M, data) M(37, data)
#define REFLECT_R1_38(M, data) REFLECT_R1_37(M, data) M(38, data)
#define REFLECT_R1_39(M, data) REFLECT_R1_38(M, data) M(39, data)
#define REFLECT_R1_40(M, data) REFLECT_R1_39(M, data) M(40, data)
#define REFLECT_R1_41(M, data) REFLECT_R1_40(M, data) M(41, data)
#define REFLECT_R1_42(M, data) REFLECT_R1_41(M, data) M(42, data)
#define REFLECT_R1_43(M, data) REFLECT_R1_42(M, data) M(43, data)
#define REFLECT_R1_44(M, data) REFLECT_R1_43(M, data) M(44, data)
#define REFLECT_R1_45(M, data) REFLECT_R1_44(M, data) M(45, data)
#define REFLECT_R1_46(M, data) REFLECT_R1_45(M, data) M(46, data)
#define REFLECT_R1_47(M, data) REFLECT_R1_46(M, data) M(47, data)
#define REFLECT_R1_48(M, data) REFLECT_R1_47(M, data) M(48, data)
#define REFLECT_R1_49(M, data) REFLECT_R1_48(M, data) M(49, data)
#define REFLECT_R1_50(M, data) REFLECT_R1_49(M, data) M(50, data)
#define REFLECT_R1_51(M, data) REFLECT_R1_50(M, data) M(51, data)
#define REFLECT_R1_52(M, data) REFLECT_R1_51(M, data) M(52, data)
#define REFLECT_R1_53(M, data) REFLECT_R1_52(M, data) M(53, data)
#define REFLECT_R1_54(M, data) REFLECT_R1_53(M, data) M(54, data)
#define REFLECT_R1_55(M, data) REFLECT_R1_54(M, data) M(55, data)
#define REFLECT_R1_56(M, data) REFLECT_R1_55(M, data) M(56, data)
#define REFLECT_R1_57(M, data) REFLECT_R1_56(M, data) M(57, data)
#define REFLECT_R1_58(M, data) REFLECT_R1_57(M, data) M(58, data)
#define REFLECT_R1_59(M, data) REFLECT_R1_58(M, data) M(59, data)
#define REFLECT_R1_60(M, data) REFLECT_R1_59(M, data) M(60, data)
#define REFLECT_R1_61(M, data) REFLECT_R1_60(M, data) M(61, data)
#define REFLECT_R1_62(M, data) REFLECT_R1_61(M, data) M(62, data)
#define REFLECT_R1_63(M, data) REFLECT_R1_62(M, data) M(63, data)
#define REFLECT_R1_64(M, data) REFLECT_R1_63(M, data) M(64, data)
#define REFLECT_R1_65(M, data) REFLECT_R1_64(M, data) M(65, data)
#define REFLECT_R1_66(M, data) REFLECT_R1_65(M, data) M(66, data)
#define REFLECT_R1_67(M, data) REFLECT_R1_66(M, data) M(67, data)
#define REFLECT_R1_68(M, data) REFLECT_R1_67(M, data) M(68, data)
#define REFLECT_R1_69(M, data) REFLECT_R1_68(M, data) M(69, data)
#define REFLECT_R1_70(M, data) REFLECT_R1_69(M, data) M(70, data)
#define REFLECT_R1_71(M, data) REFLECT_R1_70(M, data) M(71, data)
#define REFLECT_R1_72(M, data) REFLECT_R1_71(M, data) M(72, data)
#define REFLECT_R1_73(M, data) REFLECT_R1_72(M, data) M(73, data)
#define REFLECT_R1_74(M, data) REFLECT_R1_73(M, data) M(74, data)
#define REFLECT_R1_75(M, data) REFLECT_R1_74(M, data) M(75, data)
#define REFLECT_R1_76(M, data) REFLECT_R1_75(M, data) M(76, data)
#define REFLECT_R1_77(M, data) REFLECT_R1_76(M, data) M(77, data)
#define REFLECT_R1_78(M, data) REFLECT_R1_77(M, data) M(78, data)
#define REFLECT_R1_79(M, data) REFLECT_R1_78(M, data) M(79, data)
#define REFLECT_R1_80(M, data) REFLECT_R1_79(M, data) M(80, data)
#define REFLECT_R1_81(M, data) REFLECT_R1_80(M, data) M(81, data)
#define REFLECT_R1_82(M, data) REFLECT_R1_81(M, data) M(82, data)
#define REFLECT_R1_83(M, data) REFLECT_R1_82(M, data) M(83, data)
#define REFLECT_R1_84(M, data) REFLECT_R1_83(M, data) M(84, data)
#define REFLECT_R1_85(M, data) REFLECT_R1_84(M, data) M(85, data)
#define REFLECT_R1_86(M, data) REFLECT_R1_85(M, data) M(86, data)
#define REFLECT_R1_87(M, data) REFLECT_R1_86(M, data) M(87, data)
#define REFLECT_R1_88(M, data) REFLECT_R1_87(M, data) M(88, data)
#define REFLECT_R1_89(M, data) REFLECT_R1_88(M, data) M(89, data)
#define REFLECT_R1_90(M, data) REFLECT_R1_89(M, data) M(90, data)
#define REFLECT_R1_91(M, data) REFLECT_R1_90(M, data) M(91, data)
#define REFLECT_R1_92(M, data) REFLECT_R1_91(M, data) M(92, data)
#define REFLECT_R1_93(M, data) REFLECT_R1_92(M, data) M(93, data)
#define REFLECT_R1_94(M, data) REFLECT_R1_93(M, data) M(94, data)
#define REFLECT_R1_95(M, data) REFLECT_R1_94(M, data) M(95, data)
#define REFLECT_R1_96(M, data) REFLECT_R1_95(M, data) M(96, data)
#define REFLECT_R1_97(M, data) REFLECT_R1_96(M, data) M(97, data)
#define REFLECT_R1_98(M, data) REFLECT_R1_97(M, data) M(98, data)
#define REFLECT_R1_99(M, data) REFLECT_R1_98(M, data) M(99, data)
#define REFLECT_R1_100(M, data) REFLECT_R1_99(M, data) M(100, data)
#define REFLECT_R1_101(M, data) REFLECT_R1_100(M, data) M(101, data)
#define REFLECT_R1_102(M, data) REFLECT_R1_101(M, data) M(102, data)
#define REFLECT_R1_103(M, data) REFLECT_R1_102(M, data) M(103, data)
#define REFLECT_R1_104(M, data) REFLECT_R1_103(M, data) M(104, data)
#define REFLECT_R1_105(M, data) REFLECT_R1_104(M, data) M(105, data)
#define REFLECT_R1_106(M, data) REFLECT_R1_105(M, data) M(106, data)
#define REFLECT_R1_107(M, data) REFLECT_R1_106(M, data) M(107, data)
#define REFLECT_R1_108(M, data) REFLECT_R1_107(M, data) M(108, data)
#define REFLECT_R1_109(M, data) REFLECT_R1_108(M, data) M(109, data)
#define REFLECT_R1_110(M, data) REFLECT_R1_109(M, data) M(110, data)
#define REFLECT_R1_111(M, data) REFLECT_R1_110(M, data) M(111, data)
#define REFLECT_R1_112(M, data) REFLECT_R1_111(M, data) M(112, data)
#define REFLECT_R1_113(M, data) REFLECT_R1_112(M, data) M(113, data)
#define REFLECT_R1_114(M, data) REFLECT_R1_113(M, data) M(114, data)
#define REFLECT_R1_115(M, data) REFLECT_R1_114(M, data) M(115, data)
#define REFLECT_R1_116(M, data) REFLECT_R1_115(M, data) M(116, data)
#define REFLECT_R1_117(M, data) REFLECT_R1_116(M, data) M(117, data)
#define REFLECT_R1_118(M, data) REFLECT_R1_117(M, data) M(118, data)
#define REFLECT_R1_119(M, data) REFLECT_R1_118(M, data) M(119, data)
#define REFLECT_R1_120(M, data) REFLECT_R1_119(M, data) M(120, data)
#define REFLECT_R1_121(M, data) REFLECT_R1_120(M, data) M(121, data)
#define REFLECT_R1_122(M, data) REFLECT_R1_121(M, data) M(122, data)
#define REFLECT_R1_123(M, data) REFLECT_R1_122(M, data) M(123, data)
#define REFLECT_R1_124(M, data) REFLECT_R1_123(M, data) M(124, data)
#define REFLECT_R1_125(M, data) REFLECT_R1_124(M, data) M(125, data)
#define REFLECT_R1_126(M, data) REFLECT_R1_125(M, data) M(126, data)
#define REFLECT_R1_127(M, data) REFLECT_R1_126(M, data) M(127, data)
#define REFLECT_R1_128(M, data) REFLECT_R1_127(M, data) M(128, data)
#define REFLECT_R1_129(M, data) REFLECT_R1_128(M, data) M(129, data)
#define REFLECT_R1_130(M, data) REFLECT_R1_129(M, data) M(130, data)
#define REFLECT_R1_131(M, data) REFLECT_R1_130(M, data) M(131, data)
#define REFLECT_R1_132(M, data) REFLECT_R1_131(M, data) M(132, data)
#define REFLECT_R1_133(M, data) REFLECT_R1_132(M, data) M(133, data)
#define REFLECT_R1_134(M, data) REFLECT_R1_133(M, data) M(134, data)
#define REFLECT_R1_135(M, data) REFLECT_R1_134(M, data) M(135, data)
#define REFLECT_R1_136(M, data) REFLECT_R1_135(M, data) M(136, data)
#define REFLECT_R1_137(M, data) REFLECT_R1_136(M, data) M(137, data)
#define REFLECT_R1_138(M, data) REFLECT_R1_137(M, data) M(138, data)
#define REFLECT_R1_139(M, data) REFLECT_R1_138(M, data) M(139, data)
#define REFLECT_R1_140(M, data) REFLECT_R1_139(M, data) M(140, data)
#define REFLECT_R1_141(M, data) REFLECT_R1_140(M, data) M(141, data)
#define REFLECT_R1_142(M, data) REFLECT_R1_141(M, data) M(142, data)
#define REFLECT_R1_143(M, data) REFLECT_R1_142(M, data) M(143, data)
#define REFLECT_R1_144(M, data) REFLECT_R1_143(M, data) M(144, data)
#define REFLECT_R1_145(M, data) REFLECT_R1_144(M, data) M(145, data)
#define REFLECT_R1_146(M, data) REFLECT_R1_145(M, data) M(146, data)
#define REFLECT_R1_147(M, data) REFLECT_R1_146(M, data) M(147, data)
#define REFLECT_R1_148(M, data) REFLECT_R1_147(M, data) M(148, data)
#define REFLECT_R1_149(M, data) REFLECT_R1_148(M, data) M(149, data)
#define REFLECT_R1_150(M, data) REFLECT_R1_149(M, data) M(150, data)
#define REFLECT_R1_151(M, data) REFLECT_R1_150(M, data) M(151, data)
#define REFLECT_R1_152(M, data) REFLECT_R1_151(M, data) M(152, data)
#define REFLECT_R1_153(M, data) REFLECT_R1_152(M, data) M(153, data)
#define REFLECT_R1_154(M, data) REFLECT_R1_153(M, data) M(154, data)
#define REFLECT_R1_155(M, data) REFLECT_R1_154(M, data) M(155, data)
#define REFLECT_R1_156(M, data) REFLECT_R1_155(M, data) M(156, data)
#define REFLECT_R1_157(M, data) REFLECT_R1_156(M, data) M(157, data)
#define REFLECT_R1_158(M, data) REFLECT_R1_157(M, data) M(158, data)
#define REFLECT_R1_159(M, data) REFLECT_R1_158(M, data) M(159, data)
#define REFLECT_R1_160(M, data) REFLECT_R1_159(M, data) M(160, data)
#define REFLECT_R1_161(M, data) REFLECT_R1_160(M, data) M(161, data)
#define REFLECT_R1_162(M, data) REFLECT_R1_161(M, data) M(162, data)
#define REFLECT_R1_163(M, data) REFLECT_R1_162(M, data) M(163, data)
#define REFLECT_R1_164(M, data) REFLECT_R1_163(M, data) M(164, data)
#define REFLECT_R1_165(M, data) REFLECT_R1_164(M, data) M(165, data)
#define REFLECT_R1_166(M, data) REFLECT_R1_165(M, data) M(166, data)
#define REFLECT_R1_167(M, data) REFLECT_R1_166(M, data) M(167, data)
#define REFLECT_R1_168(M, data) REFLECT_R1_167(M, data) M(168, data)
#define REFLECT_R1_169(M, data) REFLECT_R1_168(M, data) M(169, data)
#define REFLECT_R1_170(M, data) REFLECT_R1_169(M, data) M(170, data)
#define REFLECT_R1_171(M, data) REFLECT_R1_170(M, data) M(171, data)
#define REFLECT_R1_172(M, data) REFLECT_R1_171(M, data) M(172, data)
#define REFLECT_R1_173(M, data) REFLECT_R1_172(M, data) M(173, data)
#define REFLECT_R1_174(M, data) REFLECT_R1_173(M, data) M(174, data)
#define REFLECT_R1_175(M, data) REFLECT_R1_174(M, data) M(175, data)
#define REFLECT_R1_176(M, data) REFLECT_R1_175(M, data) M(176, data)
#define REFLECT_R1_177(M, data) REFLECT_R1_176(M, data) M(177, data)
#define REFLECT_R1_178(M, data) REFLECT_R1_177(M, data) M(178, data)
#define REFLECT_R1_179(M, data) REFLECT_R1_178(M, data) M(179, data)
#define REFLECT_R1_180(M, data) REFLECT_R1_179(M, data) M(180, data)
#define REFLECT_R1_181(M, data) REFLECT_R1_180(M, data) M(181, data)
#define REFLECT_R1_182(M, data) REFLECT_R1_181(M, data) M(182, data)
#define REFLECT_R1_183(M, data) REFLECT_R1_182(M, data) M(183, data)
#define REFLECT_R1_184(M, data) REFLECT_R1_183(M, data) M(184, data)
#define REFLECT_R1_185(M, data) REFLECT_R1_184(M, data) M(185, data)
#define REFLECT_R1_186(M, data) REFLECT_R1_185(M, data) M(186, data)
#define REFLECT_R1_187(M, data) REFLECT_R1_186(M, data) M(187, data)
#define REFLECT_R1_188(M, data) REFLECT_R1_187(M, data) M(188, data)
#define REFLECT_R1_189(M, data) REFLECT_R1_188(M, data) M(189, data)
#define REFLECT_R1_190(M, data) REFLECT_R1_189(M, data) M(190, data)
#define REFLECT_R1_191(M, data) REFLECT_R1_190(M, data) M(191, data)
#define REFLECT_R1_192(M, data) REFLECT_R1_191(M, data) M(192, data)
#define REFLECT_R1_193(M, data) REFLECT_R1_192(M, data) M(193, data)
#define REFLECT_R1_194(M, data) REFLECT_R1_193(M, data) M(194, data)
#define REFLECT_R1_195(M, data) REFLECT_R1_194(M, data) M(195, data)
#define REFLECT_R1_196(M, data) REFLECT_R1_195(M, data) M(196, data)
#define REFLECT_R1_197(M, data) REFLECT_R1_196(M, data) M(197, data)
#define REFLECT_R1_198(M, data) REFLECT_R1_197(M, data) M(198, data)
#define REFLECT_R1_199(M, data) REFLECT_R1_198(M, data) M(199, data)
#define REFLECT_R1_200(M, data) REFLECT_R1_199(M, data) M(200, data)
#define REFLECT_R1_201(M, data) REFLECT_R1_200(M, data) M(201, data)
#define REFLECT_R1_202(M, data) REFLECT_R1_201(M, data) M(202, data)
#define REFLECT_R1_203(M, data) REFLECT_R1_202(M, data) M(203, data)
#define REFLECT_R1_204(M, data) REFLECT_R1_203(M, data) M(204, data)
#define REFLECT_R1_205(M, data) REFLECT_R1_204(M, data) M(205, data)
#define REFLECT_R1_206(M, data) REFLECT_R1_205(M, data) M(206, data)
#define REFLECT_R1_207(M, data) REFLECT_R1_206(M, data) M(207, data)
#define REFLECT_R1_208(M, data) REFLECT_R1_207(M, data) M(208, data)
#define REFLECT_R1_209(M, data) REFLECT_R1_208(M, data) M(209, data)
#define REFLECT_R1_210(M, data) REFLECT_R1_209(M, data) M(210, data)
#define REFLECT_R1_211(M, data) REFLECT_R1_210(M, data) M(211, data)
#define REFLECT_R1_212(M, data) REFLECT_R1_211(M, data) M(212, data)
#define REFLECT_R1_213(M, data) REFLECT_R1_212(M, data) M(213, data)
#define REFLECT_R1_214(M, data) REFLECT_R1_213(M, data) M(214, data)
#define REFLECT_R1_215(M, data) REFLECT_R1_214(M, data) M(215, data)
#define REFLECT_R1_216(M, data) REFLECT_R1_215(M, data) M(216, data)
#define REFLECT_R1_217(M, data) REFLECT_R1_216(M, data) M(217, data)
#define REFLECT_R1_218(M, data) REFLECT_R1_217(M, data) M(218, data)
#define REFLECT_R1_219(M, data) REFLECT_R1_218(M, data) M(219, data)
#define REFLECT_R1_220(M, data) REFLECT_R1_219(M, data) M(220, data)
#define REFLECT_R1_221(M, data) REFLECT_R1_220(M, data) M(221, data)
#define REFLECT_R1_222(M, data) REFLECT_R1_221(M, data) M(222, data)
#define REFLECT_R1_223(M, data) REFLECT_R1_222(M, data) M(223, data)
#define REFLECT_R1_224(M, data) REFLECT_R1_223(M, data) M(224, data)
#define REFLECT_R1_225(M, data) REFLECT_R1_224(M, data) M(225, data)
#define REFLECT_R1_226(M, data) REFLECT_R1_225(M, data) M(226, data)
#define REFLECT_R1_227(M, data) REFLECT_R1_226(M, data) M(227, data)
#define REFLECT_R1_228(M, data) REFLECT_R1_227(M, data) M(228, data)
#define REFLECT_R1_229(M, data) REFLECT_R1_228(M, data) M(229, data)
#define REFLECT_R1_230(M, data) REFLECT_R1_229(M, data) M(230, data)
#define REFLECT_R1_231(M, data) REFLECT_R1_230(M, data) M(231, data)
#define REFLECT_R1_232(M, data) REFLECT_R1_231(M, data) M(232, data)
#define REFLECT_R1_233(M, data) REFLECT_R1_232(M, data) M(233, data)
#define REFLECT_R1_234(M, data) REFLECT_R1_233(M, data) M(234, data)
#define REFLECT_R1_235(M, data) REFLECT_R1_234(M, data) M(235, data)
#define REFLECT_R1_236(M, data) REFLECT_R1_235(M, data) M(236, data)
#define REFLECT_R1_237(M, data) REFLECT_R1_236(M, data) M(237, data)
#define REFLECT_R1_238(M, data) REFLECT_R1_237(M, data) M(238, data)
#define REFLECT_R1_239(M, data) REFLECT_R1_238(M, data) M(239, data)
#define REFLECT_R1_240(M, data) REFLECT_R1_239(M, data) M(240, data)
#define REFLECT_R1_241(M, data) REFLECT_R1_240(M, data) M(241, data)
#define REFLECT_R1_242(M, data) REFLECT_R1_241(M, data) M(242, data)
#define REFLECT_R1_243(M, data) REFLECT_R1_242(M, data) M(243, data)
#define REFLECT_R1_244(M, data) REFLECT_R1_243(M, data) M(244, data)
#define REFLECT_R1_245(M, data) REFLECT_R1_244(M, data) M(245, data)
#define REFLECT_R1_246(M, data) REFLECT_R1_245(M, data) M(246, data)
#define REFLECT_R1_247(M, data) REFLECT_R1_246(M, data) M(247, data)
#define REFLECT_R1_248(M, data) REFLECT_R1_247(M, data) M(248, data)
#define REFLECT_R1_249(M, data) REFLECT_R1_248(M, data) M(249, data)
#define REFLECT_R1_250(M, data) REFLECT_R1_249(M, data) M(250, data)
#define REFLECT_R1_251(M, data) REFLECT_R1_250(M, data) M(251, data)
#define REFLECT_R1_252(M, data) REFLECT_R1_251(M, data) M(252, data)
#define REFLECT_R1_253(M, data) REFLECT_R1_252(M, data) M(253, data)
#define REFLECT_R1_254(M, data) REFLECT_R1_253(M, data) M(254, data)
#define REFLECT_R1_255(M, data) REFLECT_R1_254(M, data) M(255, data)
#define REFLECT_R1_256(M, data) REFLECT_R1_255(M, data) M(256, data)

// === REFLECT_NARG: 可变参数计数 (1~20) ===
#define REFLECT_NARG(...) \
    REFLECT_NARG_(__VA_ARGS__, 20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1)
#define REFLECT_NARG_(a1,a2,a3,a4,a5,a6,a7,a8,a9,a10,a11,a12,a13,a14,a15,a16,a17,a18,a19,a20,N,...) N

// === REFLECT_FOR_EACH_DATA: 对每个可变参数 arg 调用 M(data, arg) ===
// 用法: REFLECT_FOR_EACH_DATA(MACRO, data, a, b, c) → MACRO(data, a) MACRO(data, b) MACRO(data, c)
// 支持 1~20 个参数
#define REFLECT_FOR_EACH_DATA(M, data, ...) \
    REFLECT_CAT(REFLECT_FED_, REFLECT_NARG(__VA_ARGS__))(M, data, __VA_ARGS__)

#define REFLECT_FED_1(M, data, x1) M(data, x1)
#define REFLECT_FED_2(M, data, x1, x2) M(data, x1) M(data, x2)
#define REFLECT_FED_3(M, data, x1, x2, x3) M(data, x1) M(data, x2) M(data, x3)
#define REFLECT_FED_4(M, data, x1, x2, x3, x4) M(data, x1) M(data, x2) M(data, x3) M(data, x4)
#define REFLECT_FED_5(M, data, x1, x2, x3, x4, x5) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5)
#define REFLECT_FED_6(M, data, x1, x2, x3, x4, x5, x6) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6)
#define REFLECT_FED_7(M, data, x1, x2, x3, x4, x5, x6, x7) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7)
#define REFLECT_FED_8(M, data, x1, x2, x3, x4, x5, x6, x7, x8) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8)
#define REFLECT_FED_9(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9)
#define REFLECT_FED_10(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10)
#define REFLECT_FED_11(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10) M(data, x11)
#define REFLECT_FED_12(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10) M(data, x11) M(data, x12)
#define REFLECT_FED_13(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10) M(data, x11) M(data, x12) M(data, x13)
#define REFLECT_FED_14(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10) M(data, x11) M(data, x12) M(data, x13) M(data, x14)
#define REFLECT_FED_15(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10) M(data, x11) M(data, x12) M(data, x13) M(data, x14) M(data, x15)
#define REFLECT_FED_16(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15, x16) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10) M(data, x11) M(data, x12) M(data, x13) M(data, x14) M(data, x15) M(data, x16)
#define REFLECT_FED_17(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15, x16, x17) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10) M(data, x11) M(data, x12) M(data, x13) M(data, x14) M(data, x15) M(data, x16) M(data, x17)
#define REFLECT_FED_18(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15, x16, x17, x18) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10) M(data, x11) M(data, x12) M(data, x13) M(data, x14) M(data, x15) M(data, x16) M(data, x17) M(data, x18)
#define REFLECT_FED_19(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15, x16, x17, x18, x19) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10) M(data, x11) M(data, x12) M(data, x13) M(data, x14) M(data, x15) M(data, x16) M(data, x17) M(data, x18) M(data, x19)
#define REFLECT_FED_20(M, data, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15, x16, x17, x18, x19, x20) M(data, x1) M(data, x2) M(data, x3) M(data, x4) M(data, x5) M(data, x6) M(data, x7) M(data, x8) M(data, x9) M(data, x10) M(data, x11) M(data, x12) M(data, x13) M(data, x14) M(data, x15) M(data, x16) M(data, x17) M(data, x18) M(data, x19) M(data, x20)

// ============================================================================
// ============================================================================

// aggregate_traverse.hpp - 聚合类型编译期字段计数与遍历
// 命名空间: reflect


static_assert(REFLECT_MAX_FIELDS == 16 ||
              REFLECT_MAX_FIELDS == 32 ||
              REFLECT_MAX_FIELDS == 64 ||
              REFLECT_MAX_FIELDS == 128 ||
              REFLECT_MAX_FIELDS == 256,
              "REFLECT_MAX_FIELDS must be 16/32/64/128/256");


namespace reflect {
namespace detail {

// 通用转换类型 (SFINAE 探测用)
struct any_type {
    std::size_t ignore;
    template<typename U>
    constexpr operator U() const noexcept;
};

// SFINAE 探测: T 能否用 N 个 any_type 聚合初始化
template<typename T, typename Seq, typename = void>
struct can_construct_n : std::false_type {};

template<typename T, size_t... Is>
struct can_construct_n<T, std::index_sequence<Is...>,
    std::void_t<decltype(T{any_type{Is}...})>> : std::true_type {};

template<typename T, size_t N>
inline constexpr bool can_construct_n_v =
    can_construct_n<T, std::make_index_sequence<N>>::value;

// 模板递归探测字段数
template<typename T, size_t N>
constexpr size_t detect_field_count() noexcept
{
    if constexpr (!std::is_aggregate_v<T>) { return 0; }
    else if constexpr (can_construct_n_v<T, N>) { return N; }
    else if constexpr (N > 1) { return detect_field_count<T, N - 1>(); }
    else { return 0; }
}

// 字段数超过上限检查
template<typename T>
inline constexpr bool exceeds_field_limit_v =
    can_construct_n_v<std::remove_cv_t<T>, REFLECT_MAX_FIELDS + 1>;

template<typename T>
inline constexpr size_t field_count_v =
    detect_field_count<std::remove_cv_t<T>, REFLECT_MAX_FIELDS>();

// 裸 C 数组成员检测
// 花括号初始化 T{a, b, c} 遇裸 C 数组成员发生花括号省略 (数组元素逐个吃掉初始化子句),
// 使 field_count_v 大于真实成员数; 按膨胀计数取名做结构化绑定即报出难以理解的硬错误.
// 圆括号聚合初始化 T(a, b, c) (C++20 P0960) 不发生花括号省略, 每个实参恰好初始化一个元素,
// 可接受的最大实参数即真实成员数; 两者不等即含裸数组成员.
// 嵌套聚合内的裸数组不膨胀 (花括号内为类类型时 any_type 直接转换为嵌套聚合类型, 阻断省略), 不误判.
//
// 探测起点取花括号计数: 圆括号初始化不发生花括号省略, 计数恒不超过花括号计数,
// 无裸数组成员时一次探测即命中, 免去逐级递归实例化开销.
template<typename T, typename Seq, typename = void>
struct can_paren_construct : std::false_type {};

template<typename T, size_t... Is>
struct can_paren_construct<T, std::index_sequence<Is...>,
    std::void_t<decltype(T(any_type{Is}...))>> : std::true_type {};

template<typename T, size_t N>
inline constexpr bool can_paren_construct_n_v = can_paren_construct<T, std::make_index_sequence<N>>::value;

template<typename T, size_t N>
constexpr size_t detect_paren_field_count() noexcept
{
    if constexpr (!std::is_aggregate_v<T>)
    {
        return 0;
    }
    else if constexpr (can_paren_construct_n_v<T, N>)
    {
        return N;
    }
    else if constexpr (N > 1)
    {
        return detect_paren_field_count<T, N - 1>();
    }
    else
    {
        return 0;
    }
}

template<typename T>
inline constexpr size_t paren_field_count_v =
    detect_paren_field_count<std::remove_cv_t<T>, field_count_v<T>>();

// 探测可靠性自检: 探针含聚合元素, 按 P0960 应接受由 any_type 转换出的聚合元素.
// - 不支持圆括号聚合初始化的编译器 (旧版 GCC / Apple Clang) 探测恒失败;
// - MSVC 拒绝需要用户定义转换的聚合元素, 探测计数少计, 不可据以判定.
// 两种情形均整体停用本判定 (退回不诊断), 不会把合法聚合误报为含裸数组成员.
struct paren_init_probe_element
{
    int value;
};

struct paren_init_probe
{
    paren_init_probe_element element;
    double scalar;
};

inline constexpr bool paren_init_supported_v = can_paren_construct_n_v<paren_init_probe, 2>;

// 裸 C 数组成员: 花括号省略使计数膨胀 (花括号计数 > 成员数), 据此判定 (空聚合计数为 0 不触发)
template<typename T>
inline constexpr bool has_raw_array_member_v =
    std::is_aggregate_v<std::remove_cv_t<T>> &&
    paren_init_supported_v &&
    (field_count_v<T> > paren_field_count_v<T>);

// 基类含数据成员的聚合: 结构化绑定在 GCC/Clang 上无法分解
// (both it and its base class have non-static data members).
// 这类聚合必然不是 standard-layout (基类与派生类都有非静态数据成员),
// 以此做保守判定, 引导调用方手工注册字段, 避免 cryptic 硬错误.
template<typename T>
inline constexpr bool aggregate_has_data_base_v =
    std::is_aggregate_v<std::remove_cv_t<T>> &&
    std::is_class_v<std::remove_cv_t<T>> &&
    !std::is_standard_layout_v<std::remove_cv_t<T>>;

// === 宏生成器 ===
#define REFLECT_VAR(i, data) REFLECT_CAT(m, i)
#define REFLECT_CALL(i, f) f(REFLECT_CAT(m, i), i);
#define REFLECT_BRANCH(i, data) \
    else if constexpr (N == i) { \
        auto& [REFLECT_ENUM(i, REFLECT_VAR, ~)] = obj; \
        REFLECT_REPEAT(i, REFLECT_CALL, f) \
    }

// 按值结构化绑定求成员 sizeof 之和 (位域可按值绑定, 引用绑定不可)
// (void) 引用各绑定名: decltype 不计为引用, 否则 MSVC /W4 报 C4189
#define REFLECT_SIZE_USE(i, data) (void)REFLECT_CAT(m, i);
#define REFLECT_SIZE_CALL(i, data) + sizeof(decltype(REFLECT_CAT(m, i)))
#define REFLECT_SIZE_BRANCH(i, data) \
    else if constexpr (N == i) \
    { \
        auto [REFLECT_ENUM(i, REFLECT_VAR, ~)] = obj; \
        REFLECT_REPEAT(i, REFLECT_SIZE_USE, ~) \
        return 0 REFLECT_REPEAT(i, REFLECT_SIZE_CALL, ~); \
    }

template<typename T>
constexpr size_t member_size_sum() noexcept
{
    using type = std::remove_cv_t<T>;
    constexpr size_t N = field_count_v<type>;
    type obj{};
    if constexpr (N == 0) { return 0; }
    REFLECT_REPEAT1(REFLECT_MAX_FIELDS, REFLECT_SIZE_BRANCH, ~)
    return 0;
}

// 位域判定: 成员声明类型 sizeof 之和 > 对象 sizeof (位域打包共享存储)
// 仅限可平凡复制且可默认构造聚合 (按值绑定安全, 不引入新的硬错误);
// 裸数组已排除, 避免 arity 错配。
// 局限: [[no_unique_address]] 空成员/匿名 union 可能误判 (本库未使用)
template<typename T>
inline constexpr bool has_bitfield_v = []() constexpr -> bool
{
    using type = std::remove_cv_t<T>;
    if constexpr (std::is_aggregate_v<type> &&
                  std::is_trivially_copyable_v<type> &&
                  std::is_default_constructible_v<type> &&
                  !aggregate_has_data_base_v<type> &&
                  field_count_v<type> > 0 &&
                  !has_raw_array_member_v<type>)
    {
        return member_size_sum<type>() > sizeof(type);
    }
    else
    {
        return false;
    }
}();

template<typename T, typename F>
LCF_FORCE_INLINE void for_each_member(T& obj, F&& f)
{
    using type = std::remove_cv_t<T>;
    constexpr size_t N = field_count_v<type>;
    if constexpr (aggregate_has_data_base_v<type>)
    {
        static_assert(!aggregate_has_data_base_v<type>,
                      "Aggregate has a base class with data members: structured binding "
                      "cannot decompose it. Register manually with add_type<T>() + "
                      "add_field<T,M>(name, &T::member) instead of add_aggregate_type<T>()");
        return;
    }
    else
    {
    static_assert(!exceeds_field_limit_v<type>,
                  "Field count exceeds REFLECT_MAX_FIELDS (max 256): "
                  "register the type with add_type and map all fields via add_fields");
    static_assert(!has_raw_array_member_v<type>,
                  "Aggregate has a raw C array member: brace elision inflates the field "
                  "count and breaks structured binding. Register manually with "
                  "add_type<T>() + add_field<T,M>(name, &T::member) instead of add_aggregate_type<T>()");
    static_assert(!has_bitfield_v<type>,
                  "Aggregate has bitfield members: structured binding cannot bind references "
                  "to bitfields. Register manually with add_type<T>() + "
                  "add_field<T,M>(name, &T::member) instead of add_aggregate_type<T>()");
    if constexpr (N == 0) { return; }
    REFLECT_REPEAT1(REFLECT_MAX_FIELDS, REFLECT_BRANCH, ~)
    }
}

#undef REFLECT_VAR
#undef REFLECT_CALL
#undef REFLECT_BRANCH
#undef REFLECT_SIZE_CALL
#undef REFLECT_SIZE_USE
#undef REFLECT_SIZE_BRANCH

} // namespace detail
} // namespace reflect

// ============================================================================
