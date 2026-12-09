#include <stddef.h>
#include <string.h>

#include "data.h"
#include "lineup.h"
#include "glow.h"

/* Display order in the Settings dialog = order of this table.
   Keys are stable names (settings file, old registry); names are what the user sees.
   Glow column: exhaust glow color (glow.h); only faces of that color flicker.
   Category column: which maneuvers it flies unless set otherwise
   (FlyByCategoryManeuverOff below).
   Last column (two-model aircraft only): what each version is called in
   Configure aircraft ("Versions" ticks, [Aircraft.KEY] Versions=). */
const FLYBY_AIRCRAFT FlyByAircraft[]=
{
	{"A6",       "A-6 Intruder",                  {A6,       NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_ATTACK},
	{"A10",      "A-10 Thunderbolt II",           {A10,      NULL},     FLYBY_GLOW_SALMON,       FLYBY_CAT_ATTACK},
	{"AV8B",     "AV-8B Harrier II",              {AV8B,     NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_FIGHTER},
	{"B1B",      "B-1B Lancer",                   {B1SPD,    B1SWBK},   FLYBY_GLOW_ORANGE,       FLYBY_CAT_BOMBER,  {"Wings spread","Wings swept"}},
	{"B2",       "B-2 Spirit",                    {B2,       NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_BOMBER},
	{"ANGELS",   "Blue Angels F/A-18",            {ANGELS,   NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_FIGHTER},
	{"EA6B",     "EA-6B Prowler",                 {EA6B,     NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_ATTACK},
	{"F14",      "F-14 Tomcat",                   {F14SPRD,  F14SWBK},  FLYBY_GLOW_ORANGE,       FLYBY_CAT_FIGHTER, {"Wings spread","Wings swept"}},
	{"F15",      "F-15 Eagle",                    {F15,      NULL},     FLYBY_GLOW_RED,          FLYBY_CAT_FIGHTER},
	{"F16",      "F-16 Fighting Falcon",          {F16,      NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_FIGHTER},
	{"F18",      "F/A-18 Hornet",                 {F18,      NULL},     FLYBY_GLOW_SALMON,       FLYBY_CAT_FIGHTER},
	{"F22",      "F-22 Raptor",                   {F22,      NULL},     FLYBY_GLOW_RED,          FLYBY_CAT_FIGHTER},
	{"F86BLUE",  "F-86 Sabre (Blue Impulse)",     {F86BLUE,  NULL},     FLYBY_GLOW_LIGHTORANGE,  FLYBY_CAT_FIGHTER},
	{"F104",     "F-104 Starfighter",             {F104,     NULL},     FLYBY_GLOW_LIGHTORANGE,  FLYBY_CAT_FIGHTER},
	{"F105G",    "F-105G Wild Weasel",            {F105G,    NULL},     FLYBY_GLOW_LIGHTORANGE,  FLYBY_CAT_ATTACK},
	{"F111",     "F-111A Aardvark",               {F111SPD,  F111SWBK}, FLYBY_GLOW_ORANGE,       FLYBY_CAT_ATTACK,  {"Wings spread","Wings swept"}},
	{"F117A",    "F-117A Nighthawk",              {F117A,    NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_FIGHTER},
	{"F11F",     "F11F-1 Tiger",                  {F11F,     NULL},     FLYBY_GLOW_LIGHTORANGE,  FLYBY_CAT_FIGHTER},
	{"F4E",      "F-4E Phantom II",               {F4E,      NULL},     FLYBY_GLOW_DEEPORANGE,   FLYBY_CAT_FIGHTER},
	{"F5",       "F-5E Tiger II",                 {F5,       NULL},     FLYBY_GLOW_LIGHTORANGE,  FLYBY_CAT_FIGHTER},
	{"HANGER",   "Hangar",                        {HANGER,   NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_OTHER},
	{"MRG2000",  "Mirage 2000",                   {MRG2000,  NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_FIGHTER},
	{"MIG21",    "MiG-21 Fishbed",                {MIG21,    NULL},     FLYBY_GLOW_LIGHTORANGE,  FLYBY_CAT_FIGHTER},
	{"MIG23",    "MiG-23 Flogger",                {MIG23SPD, MIG23WBK}, FLYBY_GLOW_ORANGE,       FLYBY_CAT_FIGHTER, {"Wings spread","Wings swept"}},
	{"MIG29",    "MiG-29 Fulcrum",                {MIG29,    NULL},     FLYBY_GLOW_RED,          FLYBY_CAT_FIGHTER},
	{"MIG31",    "MiG-31 Foxhound",               {MIG31,    NULL},     FLYBY_GLOW_RED,          FLYBY_CAT_FIGHTER},
	{"F1",       "Mitsubishi F-1",                {F1,       NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_FIGHTER},
	{"RA5C",     "RA-5C Vigilante",               {RA5C,     NULL},     FLYBY_GLOW_DEEPORANGE,   FLYBY_CAT_ATTACK},
	{"S3",       "S-3 Viking",                    {S3,       NULL},     FLYBY_GLOW_SALMON,       FLYBY_CAT_ATTACK},
	{"SR71",     "SR-71A Blackbird",              {SR71,     NULL},     FLYBY_GLOW_ORANGE,       FLYBY_CAT_MACH3},
	{"VIGGEN",   "Saab 37 Viggen",                {VIGGEN,   NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_FIGHTER},
	{"SU24",     "Su-24 Fencer",                  {SU24SPD,  SU24SWBK}, FLYBY_GLOW_ORANGE,       FLYBY_CAT_ATTACK,  {"Wings spread","Wings swept"}},
	{"SU25",     "Su-25 Frogfoot",                {SU25,     NULL},     FLYBY_GLOW_SALMON,       FLYBY_CAT_ATTACK},
	{"SU27",     "Su-27 Flanker",                 {SU27,     NULL},     FLYBY_GLOW_RED,          FLYBY_CAT_FIGHTER},
	{"T2BLUE",   "T-2 (Blue Impulse)",            {T2BLUE,   NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_FIGHTER},
	{"T4BLUE",   "T-4 (Blue Impulse)",            {T4BLUE,   NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_FIGHTER},
	{"T400",     "T-400",                         {T400,     NULL},     FLYBY_GLOW_NONE,         FLYBY_CAT_FIGHTER},
	{"THUNDER",  "Thunderbirds F-16",             {THUNDER,  NULL},     FLYBY_GLOW_DEEPORANGE,   FLYBY_CAT_FIGHTER},
	{"TU160",    "Tu-160 Blackjack",              {TU160SPD, TU160WBK}, FLYBY_GLOW_ORANGE,       FLYBY_CAT_BOMBER,  {"Wings spread","Wings swept"}},
	{"XB70",     "XB-70 Valkyrie",                {XB70,     XB70DRP},  FLYBY_GLOW_ORANGE,       FLYBY_CAT_MACH3,   {"Tips flat","Tips drooped"}},
	{"YF23",     "YF-23 Black Widow II",          {YF23PAV1, YF23PAV2}, FLYBY_GLOW_RED,          FLYBY_CAT_FIGHTER, {"PAV-1","PAV-2"}},
};

const int FlyByNumAircraft=sizeof(FlyByAircraft)/sizeof(FlyByAircraft[0]);

/* The table must fit FLYBY_MAX_AIRCRAFT (lineup.h). If the build stops on
   the next line (Visual C++: error C2118, "negative subscript"), the lineup
   has outgrown it: raise FLYBY_MAX_AIRCRAFT. */
typedef char FlyByLineupFits[sizeof(FlyByAircraft)/sizeof(FlyByAircraft[0])<=FLYBY_MAX_AIRCRAFT ? 1 : -1];

/* Categories (9d): the name shown in Configure aircraft, and the built-in
   maneuvers an aircraft of that category does not fly unless ticked
   (AddManeuvers= in the settings file). Fighters, attack aircraft and the
   Hangar fly all six 1997 maneuvers, as in 1997; the heavies fly only
   Straight, Climb, 360 turn and Wingover unless ticked (user, 2026-11-26).
   Your own maneuvers: everyone. */
static const char *FlyByCategoryNameTable[FLYBY_NUM_CATEGORY]=
{
	"Fighters & display",
	"Attack & strike",
	"Mach 2-3 heavies",
	"Heavy bombers",
	"Other"
};

static const char *FlyByCategoryOffTable[FLYBY_NUM_CATEGORY]=
{
	"",                                                                          /* fighters: everything */
	"HAMMERHEAD,FALLING_LEAF,COBRA,COBRA_SPIN,PIROUETTE,BELL",                   /* attack & strike */
	"ROLL,LOOP,EIGHT,IMMELMANN,SPLIT_S,HALF_CUBAN,HESITATION,BARREL_PASS,HAMMERHEAD,FALLING_LEAF,COBRA,COBRA_SPIN,PIROUETTE,BELL", /* Mach 2-3 heavies */
	"ROLL,LOOP,EIGHT,IMMELMANN,SPLIT_S,HALF_CUBAN,HESITATION,BARREL_PASS,HAMMERHEAD,FALLING_LEAF,COBRA,COBRA_SPIN,PIROUETTE,BELL", /* heavy bombers */
	""                                                                           /* other (Hangar): everything */
};

const char *FlyByCategoryName(int category)
{
	if(category<0 || FLYBY_NUM_CATEGORY<=category)
	{
		return "";
	}
	return FlyByCategoryNameTable[category];
}

int FlyByCategoryManeuverOff(int category,const char *key)
{
	const char *q;
	size_t n;
	if(category<0 || FLYBY_NUM_CATEGORY<=category || key==NULL)
	{
		return 0;
	}
	n=strlen(key);
	q=FlyByCategoryOffTable[category];
	while(*q!=0 && n>0)
	{
		const char *e=strchr(q,',');
		size_t len=(e!=NULL ? (size_t)(e-q) : strlen(q));
		if(len==n && strncmp(q,key,n)==0)
		{
			return 1;
		}
		q+=len+(e!=NULL ? 1 : 0);
	}
	return 0;
}
