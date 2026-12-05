/*+===================================================================
  File:      quicktime_stream_components.h

  Summary:   Presentation component request selectors and argument layouts.

  Origin:    QTStreamLib from Mac OS 9.2.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

CARBON_QTS_COMPONENT(QTSPresSetPlayHints, 0x97b4, 0x69c, 0x521, 0444, stream)
CARBON_QTS_COMPONENT(QTSPresGetPlayHints, 0x9824, 0x69a, 0x522, 044, stream)
CARBON_QTS_COMPONENT(QTSPresSetActiveSegment, 0xb490, 0x6c2, 0x523, 0444, stream)
CARBON_QTS_COMPONENT(QTSPresGetActiveSegment, 0xb500, 0x67f, 0x524, 0444, stream)
CARBON_QTS_COMPONENT(QTSPresGetPicture, 0xc570, 0x6f2, 0x519, 044, stream)
CARBON_QTS_COMPONENT(QTSPresAddSourcer, 0xc5d4, 0x666, 0x900, 0444, stream)
CARBON_QTS_COMPONENT(QTSPresRemoveSourcer, 0xc644, 0x690, 0x901, 0444, stream)
CARBON_QTS_COMPONENT(QTSPresGetNumSourcers, 0xc6bc, 0x6e1, 0x902, 04, count)
CARBON_QTS_COMPONENT(QTSPresGetIndSourcer, 0xc720, 0x66e, 0x903, 0444, stream)
CARBON_QTS_COMPONENT(QTSPresHasCharacteristic, 0x9698, 0x648, 0x515, 0444, presentation)
CARBON_QTS_STATE(QTSPresGetDimensions, 0xba64, 0x66a, 0x707, 0444, 0x4c, 4, 4, false)
CARBON_QTS_STATE(QTSPresGetMatrix, 0xb8ec, 0x641, 0x705, 044, 0x54, 36, 0, false)
CARBON_QTS_STATE(QTSPresGetGWorld, 0xb630, 0x6b5, 0x701, 0444, 0x78, 4, 4, false)
CARBON_QTS_STATE(QTSPresGetGraphicsMode, 0xbbc4, 0x6d2, 0x709, 0444, 0x84, 2, 6, false)
CARBON_QTS_STATE(QTSPresGetVolumes, 0xbd20, 0x6c9, 0x801, 0444, 0x8c, 2, 2, false)
CARBON_QTS_STATE(QTSPresGetEnable, 0xb330, 0x68a, 0x51b, 044, 0x9c, 1, 0, false)
CARBON_QTS_STATE(QTSPresGetPresenting, 0xb418, 0x6fc, 0x51d, 044, 0x9d, 1, 0, false)
CARBON_QTS_STATE(QTSPresSetEnable, 0xb2c0, 0x689, 0x51a, 041, 0x9c, 1, 0, true)
CARBON_QTS_STATE(QTSPresSetPresenting, 0xb3a8, 0x6fa, 0x51c, 041, 0x9d, 1, 0, true)
