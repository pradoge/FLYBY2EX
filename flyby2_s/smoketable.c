/* The smoke table (Bucket 14a): where smoke and vapor come from on every model.
   Written by b12/sm14/smoketable.py from data.c and lineup.c (and YS Flight's smoke
   points for the models without nozzle faces). Do not edit by hand: rerun the script
   after a model changes, and its checks (handbuild-playbook.md, "Adding an aircraft").
   Model coordinates in meters: x right, y up, z forward (nose +z). A ribbon is
   {x across, z of its exhaust plane, width of its exhaust, clear, clear when it starts
   wide}; "clear" = the z behind which a ribbon starting there no longer touches the model
   in straight flight at any speed from 100 down to 12 m/s (a ribbon widens 3 m a second).
   See smoketable.h. */

#include <stddef.h>
#include "smoketable.h"

const FLYBY_SMOKE_GEOMETRY FlyBySmokeTable[]=
{
	/* A-6 Intruder: exhaust from nozzle faces; engines: a nozzle face per engine */
	{"A6",0,-9.120F,-0.703F,{8.070F,-0.135F,-2.390F},-2.390F,1,2,0,
	 {0.000F,-1.719F,1.854F,-3.969F,-3.969F},
	 {{0.000F,-1.719F,1.854F,-3.969F,-3.969F}},
	 {{-0.576F,-1.719F,0.703F,-3.169F,-3.969F},{0.576F,-1.719F,0.703F,-3.169F,-3.969F}}},
	/* A-10 Thunderbolt II: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"A10",0,-9.500F,0.678F,{8.720F,0.275F,-3.050F},-3.050F,2,2,0,
	 {0.000F,-6.220F,3.700F,-6.220F,-6.220F},
	 {{-1.449F,-6.220F,0.910F,-6.220F,-6.220F},{1.449F,-6.220F,0.910F,-6.220F,-6.220F}},
	 {{-1.449F,-6.220F,0.910F,-6.220F,-6.220F},{1.449F,-6.220F,0.910F,-6.220F,-6.220F}}},
	/* AV-8B Harrier II: exhaust from nozzle faces; engines: spread over the group */
	{"AV8B",0,-7.600F,-0.050F,{3.900F,0.065F,-2.500F},-2.500F,1,1,0,
	 {0.000F,-1.100F,1.800F,-6.600F,-6.600F},
	 {{0.000F,-1.100F,1.800F,-6.600F,-6.600F}},
	 {{0.000F,-1.100F,1.800F,-6.600F,-6.600F}}},
	/* B-1B Lancer (Wings spread): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"B1B",0,-22.400F,-1.000F,{21.000F,0.550F,-6.200F},-6.200F,2,4,0,
	 {0.000F,-11.600F,10.100F,-11.600F,-11.600F},
	 {{-3.800F,-11.600F,2.500F,-11.600F,-11.600F},{3.800F,-11.600F,2.500F,-11.600F,-11.600F}},
	 {{-4.500F,-11.600F,1.100F,-11.600F,-11.600F},{-3.100F,-11.600F,1.100F,-11.600F,-11.600F},{3.100F,-11.600F,1.100F,-11.600F,-11.600F},{4.500F,-11.600F,1.100F,-11.600F,-11.600F}}},
	/* B-1B Lancer (Wings swept): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"B1B",1,-22.400F,-1.000F,{11.950F,0.550F,-16.200F},-16.200F,2,4,0,
	 {0.000F,-11.600F,10.100F,-11.600F,-11.600F},
	 {{-3.800F,-11.600F,2.500F,-11.600F,-11.600F},{3.800F,-11.600F,2.500F,-11.600F,-11.600F}},
	 {{-4.500F,-11.600F,1.100F,-11.600F,-11.600F},{-3.100F,-11.600F,1.100F,-11.600F,-11.600F},{3.100F,-11.600F,1.100F,-11.600F,-11.600F},{4.500F,-11.600F,1.100F,-11.600F,-11.600F}}},
	/* B-2 Spirit: exhaust from nozzle faces; engines: spread over the group */
	{"B2",0,-10.780F,0.310F,{26.180F,0.000F,-8.010F},-8.010F,2,4,0,
	 {0.000F,-8.640F,10.480F,-8.640F,-8.640F},
	 {{-3.700F,-8.640F,3.080F,-8.640F,-8.640F},{3.700F,-8.640F,3.080F,-8.640F,-8.640F}},
	 {{-4.470F,-8.640F,1.540F,-8.640F,-8.640F},{-2.930F,-8.640F,1.540F,-8.640F,-8.640F},{2.930F,-8.640F,1.540F,-8.640F,-8.640F},{4.470F,-8.640F,1.540F,-8.640F,-8.640F}}},
	/* Blue Angels F/A-18: exhaust from YS Flight; engines: spread over the group, widths estimated */
	{"ANGELS",0,-8.760F,-0.350F,{5.690F,0.127F,-4.410F},-4.410F,1,2,1,
	 {0.000F,-7.750F,1.540F,-7.750F,-7.750F},
	 {{0.000F,-7.750F,1.540F,-7.750F,-7.750F}},
	 {{-0.385F,-7.750F,0.770F,-7.750F,-7.750F},{0.385F,-7.750F,0.770F,-7.750F,-7.750F}}},
	/* EA-6B Prowler: exhaust from nozzle faces; engines: a nozzle face per engine */
	{"EA6B",0,-9.570F,-0.703F,{8.070F,-0.135F,-2.390F},-2.390F,1,2,0,
	 {0.000F,-1.719F,1.854F,-3.969F,-3.969F},
	 {{0.000F,-1.719F,1.854F,-3.969F,-3.969F}},
	 {{-0.576F,-1.719F,0.703F,-3.169F,-3.969F},{0.576F,-1.719F,0.703F,-3.169F,-3.969F}}},
	/* F-14 Tomcat (Wings spread): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F14",0,-8.390F,-0.356F,{9.780F,0.610F,-3.430F},-3.430F,2,2,0,
	 {0.000F,-7.820F,3.880F,-7.820F,-7.820F},
	 {{-1.377F,-7.820F,1.090F,-7.820F,-7.820F},{1.377F,-7.820F,1.090F,-7.820F,-7.820F}},
	 {{-1.377F,-7.820F,1.090F,-7.820F,-7.820F},{1.377F,-7.820F,1.090F,-7.820F,-7.820F}}},
	/* F-14 Tomcat (Wings swept): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F14",1,-8.390F,-0.356F,{5.870F,0.610F,-7.030F},-7.030F,2,2,0,
	 {0.000F,-7.820F,3.880F,-7.820F,-7.820F},
	 {{-1.377F,-7.820F,1.090F,-7.820F,-7.820F},{1.377F,-7.820F,1.090F,-7.820F,-7.820F}},
	 {{-1.377F,-7.820F,1.090F,-7.820F,-7.820F},{1.377F,-7.820F,1.090F,-7.820F,-7.820F}}},
	/* F-15 Eagle: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F15",0,-9.680F,0.330F,{6.450F,0.650F,-4.620F},-4.620F,1,2,0,
	 {0.000F,-8.280F,2.300F,-8.280F,-8.280F},
	 {{0.000F,-8.280F,2.300F,-8.280F,-8.280F}},
	 {{-0.740F,-8.280F,0.820F,-8.280F,-8.280F},{0.740F,-8.280F,0.820F,-8.280F,-8.280F}}},
	/* F-16 Fighting Falcon: exhaust from YS Flight; engines: spread over the group, widths estimated */
	{"F16",0,-8.100F,-0.650F,{5.100F,0.000F,-4.000F},-4.000F,1,1,1,
	 {0.000F,-7.350F,0.700F,-7.350F,-7.350F},
	 {{0.000F,-7.350F,0.700F,-7.350F,-7.350F}},
	 {{0.000F,-7.350F,0.700F,-7.350F,-7.350F}}},
	/* F/A-18 Hornet: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F18",0,-8.760F,0.256F,{5.690F,0.127F,-4.410F},-4.410F,1,2,0,
	 {0.000F,-8.440F,1.540F,-8.440F,-8.440F},
	 {{0.000F,-8.440F,1.540F,-8.440F,-8.440F}},
	 {{-0.511F,-8.440F,0.510F,-8.440F,-8.440F},{0.511F,-8.440F,0.510F,-8.440F,-8.440F}}},
	/* F-22 Raptor: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F22",0,-10.240F,0.285F,{6.330F,0.290F,-5.400F},-5.400F,1,2,0,
	 {0.000F,-9.230F,2.080F,-9.230F,-9.230F},
	 {{0.000F,-9.230F,2.080F,-9.230F,-9.230F}},
	 {{-0.545F,-9.230F,0.920F,-9.230F,-9.230F},{0.545F,-9.230F,0.920F,-9.230F,-9.230F}}},
	/* F-86 Sabre (Blue Impulse): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F86BLUE",0,-7.050F,0.115F,{5.990F,-0.300F,-2.490F},-2.490F,1,1,0,
	 {0.000F,-5.930F,0.500F,-5.930F,-5.930F},
	 {{0.000F,-5.930F,0.500F,-5.930F,-5.930F}},
	 {{0.000F,-5.930F,0.500F,-5.930F,-5.930F}}},
	/* F-104 Starfighter: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F104",0,-7.220F,0.372F,{4.040F,-0.212F,-4.350F},-4.350F,1,1,0,
	 {0.000F,-6.480F,0.840F,-6.480F,-6.480F},
	 {{0.000F,-6.480F,0.840F,-6.480F,-6.480F}},
	 {{0.000F,-6.480F,0.840F,-6.480F,-6.480F}}},
	/* F-105G Wild Weasel: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F105G",0,-10.750F,-0.036F,{5.330F,-0.480F,-6.090F},-6.090F,1,1,0,
	 {0.000F,-10.300F,1.280F,-10.300F,-10.300F},
	 {{0.000F,-10.300F,1.280F,-10.300F,-10.300F}},
	 {{0.000F,-10.300F,1.280F,-10.300F,-10.300F}}},
	/* F-111A Aardvark (Wings spread): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F111",0,-12.090F,-0.703F,{9.600F,-0.148F,-4.140F},-4.140F,1,2,0,
	 {0.000F,-10.870F,2.740F,-11.520F,-11.520F},
	 {{0.000F,-10.870F,2.740F,-11.520F,-11.520F}},
	 {{-0.743F,-10.870F,1.160F,-10.870F,-11.520F},{0.743F,-10.870F,1.160F,-10.870F,-11.520F}}},
	/* F-111A Aardvark (Wings swept): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F111",1,-12.090F,-0.703F,{4.920F,-0.270F,-10.970F},-10.970F,1,2,0,
	 {0.000F,-10.870F,2.740F,-11.520F,-11.520F},
	 {{0.000F,-10.870F,2.740F,-11.520F,-11.520F}},
	 {{-0.743F,-10.870F,1.160F,-10.870F,-11.520F},{0.743F,-10.870F,1.160F,-10.870F,-11.520F}}},
	/* F-117A Nighthawk: exhaust from YS Flight; engines: spread over the group, widths estimated */
	{"F117A",0,-12.300F,0.000F,{6.700F,0.000F,-8.500F},-8.500F,1,2,1,
	 {0.000F,-9.450F,3.000F,-9.450F,-9.450F},
	 {{0.000F,-9.450F,3.000F,-9.450F,-9.450F}},
	 {{-0.750F,-9.450F,1.500F,-9.450F,-9.450F},{0.750F,-9.450F,1.500F,-9.450F,-9.450F}}},
	/* F11F-1 Tiger: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F11F",0,-8.040F,0.240F,{4.820F,0.117F,-4.730F},-4.730F,1,1,0,
	 {0.000F,-7.200F,0.900F,-7.200F,-7.200F},
	 {{0.000F,-7.200F,0.900F,-7.200F,-7.200F}},
	 {{0.000F,-7.200F,0.900F,-7.200F,-7.200F}}},
	/* F-4E Phantom II: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"F4E",0,-8.090F,0.552F,{5.960F,0.780F,-3.690F},-3.690F,1,2,0,
	 {0.000F,-4.430F,2.380F,-5.230F,-5.230F},
	 {{0.000F,-4.430F,2.380F,-5.230F,-5.230F}},
	 {{-0.774F,-4.430F,0.880F,-4.430F,-5.180F},{0.774F,-4.430F,0.880F,-4.430F,-5.180F}}},
	/* F-5E Tiger II: exhaust from glow faces; engines: a nozzle face per engine */
	{"F5",0,-8.400F,0.100F,{4.150F,-0.350F,-4.300F},-4.300F,1,2,0,
	 {0.000F,-8.400F,1.000F,-8.400F,-8.400F},
	 {{0.000F,-8.400F,1.000F,-8.400F,-8.400F}},
	 {{-0.250F,-8.400F,0.500F,-8.400F,-8.400F},{0.250F,-8.400F,0.500F,-8.400F,-8.400F}}},
	/* Hangar: exhaust from rear wall; engines: rear wall, widths estimated */
	{"HANGER",0,-30.000F,15.000F,{30.000F,15.000F,-30.000F},-30.000F,1,1,1,
	 {0.000F,-30.000F,0.000F,-30.000F,-30.000F},
	 {{0.000F,-30.000F,0.000F,-30.000F,-30.000F}},
	 {{0.000F,-30.000F,0.000F,-30.000F,-30.000F}}},
	/* Mirage 2000: exhaust from YS Flight; engines: spread over the group, widths estimated */
	{"MRG2000",0,-7.990F,0.722F,{4.610F,-0.220F,-5.770F},-5.770F,1,1,1,
	 {0.000F,-8.103F,0.999F,-8.103F,-8.103F},
	 {{0.000F,-8.103F,0.999F,-8.103F,-8.103F}},
	 {{0.000F,-8.103F,0.999F,-8.103F,-8.103F}}},
	/* MiG-21 Fishbed: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"MIG21",0,-7.000F,0.035F,{3.400F,0.000F,-2.650F},-2.650F,1,1,0,
	 {0.000F,-5.750F,0.800F,-5.750F,-5.750F},
	 {{0.000F,-5.750F,0.800F,-5.750F,-5.750F}},
	 {{0.000F,-5.750F,0.800F,-5.750F,-5.750F}}},
	/* MiG-23 Flogger (Wings spread): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"MIG23",0,-7.800F,0.000F,{7.400F,0.477F,-2.200F},-2.200F,1,1,0,
	 {0.000F,-7.000F,1.000F,-7.000F,-7.000F},
	 {{0.000F,-7.000F,1.000F,-7.000F,-7.000F}},
	 {{0.000F,-7.000F,1.000F,-7.000F,-7.000F}}},
	/* MiG-23 Flogger (Wings swept): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"MIG23",1,-7.800F,0.000F,{4.290F,0.350F,-5.800F},-5.800F,1,1,0,
	 {0.000F,-7.000F,1.000F,-7.000F,-7.000F},
	 {{0.000F,-7.000F,1.000F,-7.000F,-7.000F}},
	 {{0.000F,-7.000F,1.000F,-7.000F,-7.000F}}},
	/* MiG-29 Fulcrum: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"MIG29",0,-7.940F,-0.190F,{5.580F,0.102F,-4.440F},-4.440F,1,2,0,
	 {0.000F,-6.620F,2.460F,-6.620F,-6.620F},
	 {{0.000F,-6.620F,2.460F,-6.620F,-6.620F}},
	 {{-0.853F,-6.620F,0.760F,-6.620F,-6.620F},{0.853F,-6.620F,0.760F,-6.620F,-6.620F}}},
	/* MiG-31 Foxhound: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"MIG31",0,-11.300F,-0.050F,{6.780F,0.231F,-7.400F},-7.400F,1,2,0,
	 {0.000F,-11.300F,2.700F,-11.300F,-11.300F},
	 {{0.000F,-11.300F,2.700F,-11.300F,-11.300F}},
	 {{-0.730F,-11.300F,1.240F,-11.300F,-11.300F},{0.730F,-11.300F,1.240F,-11.300F,-11.300F}}},
	/* Mitsubishi F-1: exhaust from YS Flight; engines: spread over the group, widths estimated */
	{"F1",0,-9.000F,-0.150F,{4.200F,0.180F,-4.150F},-4.150F,1,2,1,
	 {0.000F,-7.500F,1.200F,-7.500F,-7.500F},
	 {{0.000F,-7.500F,1.200F,-7.500F,-7.500F}},
	 {{-0.300F,-7.500F,0.600F,-7.500F,-7.500F},{0.300F,-7.500F,0.600F,-7.500F,-7.500F}}},
	/* RA-5C Vigilante: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"RA5C",0,-12.290F,0.447F,{8.050F,0.920F,-6.630F},-6.630F,1,2,0,
	 {0.000F,-9.950F,2.620F,-11.550F,-11.550F},
	 {{0.000F,-9.950F,2.620F,-11.550F,-11.550F}},
	 {{-0.872F,-9.950F,0.860F,-9.950F,-11.100F},{0.872F,-9.950F,0.860F,-9.950F,-11.100F}}},
	/* S-3 Viking: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"S3",0,-7.610F,-0.199F,{10.430F,1.030F,-1.060F},-1.060F,2,2,0,
	 {0.000F,1.170F,5.380F,-4.580F,-4.580F},
	 {{-2.399F,1.170F,0.590F,1.170F,1.170F},{2.399F,1.170F,0.590F,1.170F,1.170F}},
	 {{-2.399F,1.170F,0.590F,1.170F,1.170F},{2.399F,1.170F,0.590F,1.170F,1.170F}}},
	/* SR-71A Blackbird: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"SR71",0,-15.700F,-0.100F,{8.600F,0.000F,-13.100F},-13.100F,2,2,0,
	 {0.000F,-13.700F,10.140F,-14.500F,-14.500F},
	 {{-4.270F,-13.700F,1.600F,-13.700F,-13.700F},{4.270F,-13.700F,1.600F,-13.700F,-13.700F}},
	 {{-4.270F,-13.700F,1.600F,-13.700F,-13.700F},{4.270F,-13.700F,1.600F,-13.700F,-13.700F}}},
	/* Saab 37 Viggen: exhaust from YS Flight; engines: spread over the group, widths estimated */
	{"VIGGEN",0,-8.000F,0.550F,{5.200F,-0.550F,-6.900F},-6.900F,1,1,1,
	 {0.000F,-8.000F,1.000F,-8.000F,-8.000F},
	 {{0.000F,-8.000F,1.000F,-8.000F,-8.000F}},
	 {{0.000F,-8.000F,1.000F,-8.000F,-8.000F}}},
	/* Su-24 Fencer (Wings spread): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"SU24",0,-11.520F,0.450F,{9.820F,1.180F,-4.620F},-4.620F,1,2,0,
	 {0.000F,-10.130F,2.240F,-10.130F,-10.130F},
	 {{0.000F,-10.130F,2.240F,-10.130F,-10.130F}},
	 {{-0.507F,-10.130F,1.030F,-10.130F,-10.130F},{0.507F,-10.130F,1.030F,-10.130F,-10.130F}}},
	/* Su-24 Fencer (Wings swept): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"SU24",1,-11.520F,0.450F,{5.850F,1.182F,-8.630F},-8.630F,1,2,0,
	 {0.000F,-10.130F,2.240F,-10.130F,-10.130F},
	 {{0.000F,-10.130F,2.240F,-10.130F,-10.130F}},
	 {{-0.507F,-10.130F,1.030F,-10.130F,-10.130F},{0.507F,-10.130F,1.030F,-10.130F,-10.130F}}},
	/* Su-25 Frogfoot: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"SU25",0,-8.040F,0.255F,{6.680F,0.692F,-3.000F},-3.000F,1,2,0,
	 {0.000F,-3.970F,2.180F,-4.920F,-4.920F},
	 {{0.000F,-3.970F,2.180F,-4.920F,-4.920F}},
	 {{-0.824F,-3.970F,0.530F,-3.970F,-4.620F},{0.824F,-3.970F,0.530F,-3.970F,-4.620F}}},
	/* Su-27 Flanker: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"SU27",0,-10.850F,0.036F,{7.300F,0.400F,-6.500F},-6.500F,2,2,0,
	 {0.000F,-9.100F,3.300F,-9.100F,-9.100F},
	 {{-1.302F,-9.100F,0.700F,-9.100F,-9.100F},{1.302F,-9.100F,0.700F,-9.100F,-9.100F}},
	 {{-1.302F,-9.100F,0.700F,-9.100F,-9.100F},{1.302F,-9.100F,0.700F,-9.100F,-9.100F}}},
	/* T-2 (Blue Impulse): exhaust from YS Flight; engines: spread over the group, widths estimated */
	{"T2BLUE",0,-9.000F,-0.150F,{4.200F,0.180F,-4.150F},-4.150F,1,2,1,
	 {0.000F,-7.500F,1.200F,-7.500F,-7.500F},
	 {{0.000F,-7.500F,1.200F,-7.500F,-7.500F}},
	 {{-0.300F,-7.500F,0.600F,-7.500F,-7.500F},{0.300F,-7.500F,0.600F,-7.500F,-7.500F}}},
	/* T-4 (Blue Impulse): exhaust from YS Flight; engines: spread over the group, widths estimated */
	{"T4BLUE",0,-6.500F,0.150F,{5.050F,0.035F,-2.800F},-2.800F,1,2,1,
	 {0.000F,-4.050F,1.000F,-5.000F,-5.000F},
	 {{0.000F,-4.050F,1.000F,-5.000F,-5.000F}},
	 {{-0.250F,-4.050F,0.500F,-5.000F,-5.000F},{0.250F,-4.050F,0.500F,-5.000F,-5.000F}}},
	/* T-400: exhaust from nozzle faces; engines: a nozzle face per engine */
	{"T400",0,-7.560F,0.800F,{6.770F,0.310F,-1.480F},-1.480F,2,2,0,
	 {0.000F,-3.200F,2.960F,-6.000F,-6.000F},
	 {{-1.300F,-3.200F,0.370F,-3.200F,-3.200F},{1.300F,-3.200F,0.370F,-3.200F,-3.200F}},
	 {{-1.300F,-3.200F,0.370F,-3.200F,-3.200F},{1.300F,-3.200F,0.370F,-3.200F,-3.200F}}},
	/* Thunderbirds F-16: exhaust from glow faces; engines: a nozzle cluster per engine */
	{"THUNDER",0,-8.100F,-0.002F,{5.100F,0.000F,-4.000F},-4.000F,1,1,0,
	 {0.000F,-7.700F,0.700F,-7.700F,-7.700F},
	 {{0.000F,-7.700F,0.700F,-7.700F,-7.700F}},
	 {{0.000F,-7.700F,0.700F,-7.700F,-7.700F}}},
	/* Tu-160 Blackjack (Wings spread): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"TU160",0,-25.860F,-0.630F,{21.070F,0.320F,-8.300F},-8.300F,2,4,0,
	 {0.000F,-11.810F,9.440F,-11.810F,-11.810F},
	 {{-2.799F,-11.810F,3.830F,-11.810F,-11.810F},{2.799F,-11.810F,3.830F,-11.810F,-11.810F}},
	 {{-3.865F,-11.810F,1.660F,-11.810F,-11.810F},{-1.734F,-11.810F,1.730F,-11.810F,-11.810F},{1.734F,-11.810F,1.730F,-11.810F,-11.810F},{3.865F,-11.810F,1.660F,-11.810F,-11.810F}}},
	/* Tu-160 Blackjack (Wings swept): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"TU160",1,-25.860F,-0.630F,{11.810F,0.320F,-15.000F},-15.000F,2,4,0,
	 {0.000F,-11.810F,9.440F,-11.810F,-11.810F},
	 {{-2.799F,-11.810F,3.830F,-11.810F,-11.810F},{2.799F,-11.810F,3.830F,-11.810F,-11.810F}},
	 {{-3.865F,-11.810F,1.660F,-11.810F,-11.810F},{-1.734F,-11.810F,1.730F,-11.810F,-11.810F},{1.734F,-11.810F,1.730F,-11.810F,-11.810F},{3.865F,-11.810F,1.660F,-11.810F,-11.810F}}},
	/* XB-70 Valkyrie (Tips flat): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"XB70",0,-28.400F,-1.000F,{16.080F,-0.150F,-28.300F},-28.300F,1,6,0,
	 {0.000F,-26.700F,8.440F,-26.700F,-26.700F},
	 {{0.000F,-26.700F,8.440F,-26.700F,-26.700F}},
	 {{-3.600F,-26.700F,1.240F,-26.700F,-26.700F},{-2.160F,-26.700F,1.240F,-26.700F,-26.700F},{-0.720F,-26.700F,1.240F,-26.700F,-26.700F},{0.720F,-26.700F,1.240F,-26.700F,-26.700F},{2.160F,-26.700F,1.240F,-26.700F,-26.700F},{3.600F,-26.700F,1.240F,-26.700F,-26.700F}}},
	/* XB-70 Valkyrie (Tips drooped): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"XB70",1,-28.400F,-1.000F,{12.500F,-5.797F,-28.300F},-28.300F,1,6,0,
	 {0.000F,-26.700F,8.440F,-26.700F,-26.700F},
	 {{0.000F,-26.700F,8.440F,-26.700F,-26.700F}},
	 {{-3.600F,-26.700F,1.240F,-26.700F,-26.700F},{-2.160F,-26.700F,1.240F,-26.700F,-26.700F},{-0.720F,-26.700F,1.240F,-26.700F,-26.700F},{0.720F,-26.700F,1.240F,-26.700F,-26.700F},{2.160F,-26.700F,1.240F,-26.700F,-26.700F},{3.600F,-26.700F,1.240F,-26.700F,-26.700F}}},
	/* YF-23 Black Widow II (PAV-1): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"YF23",0,-10.270F,0.392F,{6.640F,0.000F,-2.310F},-2.310F,2,2,0,
	 {0.000F,-6.560F,3.200F,-6.560F,-8.660F},
	 {{-1.170F,-6.560F,0.860F,-7.510F,-8.660F},{1.170F,-6.560F,0.860F,-7.510F,-8.660F}},
	 {{-1.170F,-6.560F,0.860F,-7.510F,-8.660F},{1.170F,-6.560F,0.860F,-7.510F,-8.660F}}},
	/* YF-23 Black Widow II (PAV-2): exhaust from glow faces; engines: a nozzle cluster per engine */
	{"YF23",1,-10.270F,0.392F,{6.640F,0.000F,-2.310F},-2.310F,2,2,0,
	 {0.000F,-6.560F,3.200F,-6.560F,-8.660F},
	 {{-1.170F,-6.560F,0.860F,-7.510F,-8.660F},{1.170F,-6.560F,0.860F,-7.510F,-8.660F}},
	 {{-1.170F,-6.560F,0.860F,-7.510F,-8.660F},{1.170F,-6.560F,0.860F,-7.510F,-8.660F}}},
};

const int FlyBySmokeTableSize=(int)(sizeof(FlyBySmokeTable)/sizeof(FlyBySmokeTable[0]));
