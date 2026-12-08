/* FLYBY2 maneuver table.

   The screensaver picks one of these at random for every pass.
   The Flight Path Viewer (pathview.exe) reads this file, lets you edit it,
   and writes it back when you choose Save. Rebuild the solution afterwards
   so the screensaver uses the new table.

   MANEUVER(KEY,"Display name") ... END_MANEUVER
   MANEUVER_AT(KEY,"Display name",meters) ... END_MANEUVER
     KEY never changes once made (it is used for settings).
     MANEUVER starts at the normal 120 m; MANEUVER_AT starts at the
     height given (the camera stays near the ground and looks up).
   MANEUVER_H / MANEUVER_AT_H: the same, but hidden (Show unticked): kept
     and editable, never flown (it can be shown in the screensaver's Settings).
   The six 1997 maneuvers (STRAIGHT ... TURN360) are fixed: they can be
     hidden but not changed; Copy one to make a version of your own.
   Steps, flown in order, 10 m per frame:
     AHEAD(meters)              straight, no smoke
     PITCH(units,sign)          sign +1 nose up, -1 nose down; smoke
     BANK(units,sign)           sign +1 roll left, -1 roll right; vapor only
     TURN(units,sign)           sign +1 turn left, -1 turn right; smoke
     YAW(units,sign)            sign +1 nose left, -1 nose right; smoke
     BARREL(units,sign,size)    barrel roll left (+1) / right (-1);
                                size = degrees the nose swings out; smoke
     HAMMERHEAD(meters,sign)    slow down over meters, pivot 180 deg
                                left (+1) / right (-1), speed up; smoke
     LEAF(swings,sign,size)     falling leaf from a nose-high climb: stall,
                                nose swings size degrees left (+1) / right (-1)
                                first, then each way; ends 60 deg nose down at
                                full speed; smoke
     COBRA(angle)               Pugachev's cobra: nose up by angle (60-150 deg,
                                past 90 the tail leads) while it slides on
                                along its line, then back; smoke
     CSPIN(angle,sign)          cobra spin: nose up by angle (60-150 deg), flat
                                spin 180 about its own up axis (nose swings
                                left (+1) / right (-1), then down), nose up to
                                level rolling upright; smoke
     PIROUETTE(angle,sign)      split-throttle pirouette: pull up to angle
                                (20-80 deg) and slow down; left (+1) / right
                                (-1) engine to idle, the nose cartwheels that
                                way and down; pull out level; smoke
     BELL(angle,meters)         Kvochur's bell: nose up by angle (70-110 deg),
                                climb until stopped, slide back meters (0-60)
                                tail first, nose drops forward; pull out level;
                                smoke
   65536 units = 360 degrees. Add _R and a last number to give a step
   its own rate in degrees per second, e.g. PITCH_R(16384,1,30).
   Steps without _R keep the 1997 rates; steps with _R and the new
   kinds end exactly on their angle. */

MANEUVER(STRAIGHT,"Straight 1997")
	AHEAD(1000)
END_MANEUVER

MANEUVER(ROLL,"Roll 1997")
	AHEAD(300)
	BANK(65536,1)     /* Roll left 360 deg */
	AHEAD(300)
END_MANEUVER

MANEUVER(LOOP,"Loop 1997")
	AHEAD(500)
	PITCH(65536,1)    /* Pitch up 360 deg */
	AHEAD(500)
END_MANEUVER

MANEUVER(CLIMB,"Climb 1997")
	AHEAD(450)
	PITCH(12800,1)    /* Pitch up 70.3125 deg */
	AHEAD(500)
END_MANEUVER

MANEUVER(EIGHT,"Eight 1997")
	AHEAD(400)
	PITCH(16384,1)    /* Pitch up 90 deg */
	AHEAD(50)
	PITCH(24576,1)    /* Pitch up 135 deg */
	BANK(98304,1)     /* Roll left 540 deg */
	PITCH(24576,1)    /* Pitch up 135 deg */
	AHEAD(50)
	PITCH(24576,1)    /* Pitch up 135 deg */
	BANK(98304,1)     /* Roll left 540 deg */
	PITCH(8192,1)     /* Pitch up 45 deg */
	AHEAD(400)
END_MANEUVER

MANEUVER(TURN360,"360 turn 1997")
	AHEAD(450)
	BANK(12800,1)     /* Roll left 70.3125 deg */
	TURN(65536,1)     /* Turn left 360 deg */
	BANK(12800,-1)    /* Roll right 70.3125 deg */
	AHEAD(500)
END_MANEUVER

MANEUVER_H(IMMELMANN,"Immelmann")
	AHEAD(340)
	PITCH_R(32768,1,45) /* Pitch up 180 deg (45 deg/s) */
	BANK_R(32768,1,180) /* Roll left 180 deg (180 deg/s) */
	AHEAD(340)
END_MANEUVER

MANEUVER_AT_H(SPLIT_S,"Split-S",600)
	AHEAD(280)
	BANK_R(32768,1,180) /* Roll left 180 deg (180 deg/s) */
	PITCH_R(32768,1,45) /* Pitch up 180 deg (45 deg/s) */
	AHEAD(100)
END_MANEUVER

MANEUVER_H(HALF_CUBAN,"Half Cuban eight")
	AHEAD(570)
	PITCH_R(40960,1,45) /* Pitch up 225 deg (45 deg/s) */
	AHEAD(60)
	BANK_R(32768,1,180) /* Roll left 180 deg (180 deg/s) */
	AHEAD(60)
	PITCH_R(8192,1,45) /* Pitch up 45 deg (45 deg/s) */
	AHEAD(170)
END_MANEUVER

MANEUVER_H(HESITATION,"Hesitation roll")
	AHEAD(320)
	BANK_R(16384,1,360) /* Roll left 90 deg (360 deg/s) */
	AHEAD(30)
	BANK_R(16384,1,360) /* Roll left 90 deg (360 deg/s) */
	AHEAD(30)
	BANK_R(16384,1,360) /* Roll left 90 deg (360 deg/s) */
	AHEAD(30)
	BANK_R(16384,1,360) /* Roll left 90 deg (360 deg/s) */
	AHEAD(370)
END_MANEUVER

MANEUVER_AT_H(WINGOVER,"Wingover",130)
	AHEAD(260)
	PITCH_R(8192,1,30) /* Pitch up 45 deg (30 deg/s) */
	BANK_R(16384,1,90) /* Roll left 90 deg (90 deg/s) */
	PITCH_R(32768,1,45) /* Pitch up 180 deg (45 deg/s) */
	BANK_R(16384,-1,90) /* Roll right 90 deg (90 deg/s) */
	PITCH_R(8192,1,30) /* Pitch up 45 deg (30 deg/s) */
	AHEAD(110)
END_MANEUVER

MANEUVER_H(BARREL_PASS,"Barrel roll pass")
	AHEAD(100)
	BARREL(65536,1,30) /* Barrel roll left 360 deg (size 30 deg) */
	AHEAD(140)
END_MANEUVER

MANEUVER_H(HAMMERHEAD,"Hammerhead")
	AHEAD(340)
	PITCH_R(16384,1,45) /* Pitch up 90 deg (45 deg/s) */
	AHEAD(50)
	HAMMERHEAD(150,1) /* Hammerhead, pivot left (slow over 150 m) */
	AHEAD(50)
	PITCH_R(16384,1,45) /* Pitch up 90 deg (45 deg/s) */
	AHEAD(500)
END_MANEUVER

MANEUVER_AT_H(FALLING_LEAF,"Falling leaf",370)
	PITCH_R(10923,1,45) /* Pitch up 60.001831 deg (45 deg/s) */
	LEAF(4,1,70)      /* Falling leaf, 4 swings starting left (70 deg) */
	PITCH_R(10923,1,45) /* Pitch up 60.001831 deg (45 deg/s) */
	AHEAD(100)
END_MANEUVER

MANEUVER_H(COBRA,"Pugachev's cobra")
	AHEAD(370)
	COBRA(21845)      /* Cobra, nose up 120 deg */
	AHEAD(430)
END_MANEUVER

MANEUVER_AT_H(COBRA_SPIN,"Cobra spin",330)
	AHEAD(250)
	CSPIN(20025,1)    /* Cobra spin, nose up 110 deg, nose swings left */
	AHEAD(300)
END_MANEUVER

MANEUVER_AT_H(PIROUETTE,"Split-throttle pirouette",220)
	AHEAD(170)
	PIROUETTE(8192,1) /* Split-throttle pirouette, climb 45 deg, left engine idle */
	AHEAD(200)
END_MANEUVER

MANEUVER_AT_H(BELL,"Kvochur's bell",160)
	AHEAD(230)
	BELL(16384,20)    /* Kvochur's bell, nose up 90 deg, slides back 20 m */
	AHEAD(240)
END_MANEUVER
