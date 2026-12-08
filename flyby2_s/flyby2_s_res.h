#ifndef FLYBY2_S_RES_H_IS_INCLUDED
#define FLYBY2_S_RES_H_IS_INCLUDED

/* scrnsave.lib opens this dialog when the user clicks "Settings". */
#define FLYBY_DLG_CONFIGURE   2003   /* == DLG_SCRNSAVECONFIGURE */

#define IDC_AIRCRAFT_LIST     1001
#define IDC_SELECT_ALL        1002
#define IDC_SELECT_NONE       1003
#define IDC_STEADY_TIMING     1004
#define IDC_GLOW_FLICKER      1005
#define IDC_EXPORT            1006
#define IDC_IMPORT            1007
#define IDC_SETTINGS_INFO     1008
#define IDC_CONFIGURE         1009
#define IDC_WIDE_VIEW         1011   /* Wide screens keep the 4:3 view (camera.h, 10a) */
#define IDC_EDIT_MANEUVERS    1010   /* Edit maneuvers... (maneditor.c, 12f-2) */

/* Configure aircraft window (configurator.c). */
#define FLYBY_DLG_AIRCRAFT    2004

#define IDC_CV_VIEW           1101
#define IDC_CV_LIST           1102
#define IDC_CV_MODEL          1103
#define IDC_CV_FLICKER        1104
#define IDC_CV_BLINK          1105
#define IDC_CV_BLINK_VAL      1106
#define IDC_CV_SWING          1107
#define IDC_CV_SWING_VAL      1108
#define IDC_CV_STEPS          1109
#define IDC_CV_STEPS_VAL      1110
#define IDC_CV_RESET          1111
#define IDC_CV_RESET_ALL      1112
#define IDC_CV_NOTE           1113
#define IDC_CV_PRESET         1114
#define IDC_CV_DISTANCE       1115
#define IDC_CV_SWEEP          1116
#define IDC_CV_GROUP          1117
#define IDC_CV_MODEL_LABEL    1118
#define IDC_CV_BLINK_LABEL    1119
#define IDC_CV_SWING_LABEL    1120
#define IDC_CV_STEPS_LABEL    1121
#define IDC_CV_FLIES          1122
#define IDC_CV_VER_LABEL      1123
#define IDC_CV_VER1           1124
#define IDC_CV_VER2           1125
#define IDC_CV_MAN_GROUP      1126
#define IDC_CV_MANEUVERS      1127
#define IDC_CV_MAN_NOTE       1128
#define IDC_CV_CANOPY_LABEL   1129
#define IDC_CV_CANOPY         1130
#define IDC_CV_GLOWCOL_LABEL  1131
#define IDC_CV_GLOWCOL        1132
#define IDC_CV_MAN_APPLY      1133
/* The "Smoke and vapor" group (Bucket 14b). */
#define IDC_CV_SMOKE_GROUP    1134
#define IDC_CV_SMOKE_SHOW     1135
#define IDC_CV_RIBBONS_LABEL  1136
#define IDC_CV_RIBBONS        1137
#define IDC_CV_WIDTH_LABEL    1138
#define IDC_CV_WIDTH          1139
#define IDC_CV_GAP_LABEL      1140
#define IDC_CV_GAP            1141
#define IDC_CV_GAP_VAL        1142
#define IDC_CV_FROM_LABEL     1143
#define IDC_CV_FROM           1144
#define IDC_CV_VGAP_LABEL     1145
#define IDC_CV_VGAP           1146
#define IDC_CV_VGAP_VAL       1147
#define IDC_CV_SMOKE_NOTE     1148
#define IDC_CV_SMOKE_ALL      1149
#define IDC_CV_SMOKE_CAT      1150

#ifndef IDC_STATIC
#define IDC_STATIC (-1)
#endif

#endif
