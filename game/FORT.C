// THE FORTRESS - un juego en primera persona sobre el motor Build de Ken Silverman.
//
// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.
//
// Este fichero es nuevo (no es de Ken); usa su motor sin cambios salvo A.ASM y KDMENG.C.
// Este fuente se escribe en UTF-8; build.sh lo pasa a CP850 antes de compilar.

#include <fcntl.h>
#include <io.h>
#include <sys\types.h>
#include <sys\stat.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <dos.h>
#include "build.h"
#include "pragmas.h"
#include "tiles.h"

#define TIMERINTSPERSECOND 280
#define TICSPERMOVE 7                 // 40 movimientos por segundo
#define MOVESPERSECOND 40
#define EYEHEIGHT (448<<4)            // ojos a 448 unidades del suelo (la z va x16)
#define STEPZ (96<<4)                 // escalón más alto que se sube andando
#define PWALLDIST 128L
#define JUMPVEL 704                   // salto: sube 221 unidades (si cambia, también JumpClimb en tools/forge/MapGen.cs)
#define CROUCHEYE (232<<4)            // agachado (Z)
#define SWIMBODY (232<<4)             // nadando, el cuerpo va encogido
#define SWIMDEPTH 300                 // con el agua más honda (sector.extra) se nada; con menos, se vadea (Deep en tools/forge/MapGen.cs)
#define FLOATEYE (48<<4)              // flotando, los ojos quedan un poco por encima del agua
#define AIRMAX (MOVESPERSECOND*20)    // el oxígeno: 20 segundos
#define PCEILDIST (eyeh+(32<<4)-STEPZ)
#define VIEWY2 167                    // la vista 3D acaba encima de la barra de estado
#define AIMY 116                      // la mira (coordenada de rotatesprite: se ve 16 píxeles por debajo del centro)
#define HUDDY 16                      // rotatesprite (sin el bit 8) centra en la ventana de la vista (0..167): sale 16 filas más arriba
#define AIMROW (AIMY-HUDDY)           // la fila de pantalla donde se ve de verdad la mira
#define AIMDOWN ((AIMROW-84)*200/168) // lo mismo en unidades de horiz: el disparo va justo a la mira

// estados de los sprites (statnum)
#define ST_ENEMY 1
#define ST_CHEST 2
#define ST_PICKUP 3
#define ST_DECOR 4
#define ST_CORPSE 5
#define ST_EFFECT 6

#define MAXLIVES 9
#define MAXAMMO 99
#define MAGSIZE 8

// --------------------------------------------------------------------- teclado y reloj (de GAME.C de Ken)
#define KEYFIFOSIZ 64
void (__interrupt __far *oldtimerhandler)();
void __interrupt __far timerhandler(void);
void (__interrupt __far *oldkeyhandler)();
void __interrupt __far keyhandler(void);
volatile char keystatus[256], keyfifo[KEYFIFOSIZ], keyfifoplc, keyfifoend;
volatile char readch, oldreadch, extended, keytemp;

static void inittimer(void)
{
	outp(0x43,0x34);
	outp(0x40,(1193181/TIMERINTSPERSECOND)&255);
	outp(0x40,(1193181/TIMERINTSPERSECOND)>>8);
	oldtimerhandler = _dos_getvect(0x8);
	_disable(); _dos_setvect(0x8, timerhandler); _enable();
}

static void uninittimer(void)
{
	outp(0x43,0x34); outp(0x40,0); outp(0x40,0);
	_disable(); _dos_setvect(0x8, oldtimerhandler); _enable();
}

void __interrupt __far timerhandler(void)
{
	totalclock++;
	outp(0x20,0x20);
}

static void initkeys(void)
{
	long i;
	keyfifoplc = 0; keyfifoend = 0;
	for(i=0;i<256;i++) keystatus[i] = 0;
	oldkeyhandler = _dos_getvect(0x9);
	_disable(); _dos_setvect(0x9, keyhandler); _enable();
}

static void uninitkeys(void)
{
	short *ptr;
	_dos_setvect(0x9, oldkeyhandler);
	ptr = (short *)0x417; *ptr &= ~0x030f;
}

void __interrupt __far keyhandler(void)
{
	oldreadch = readch; readch = kinp(0x60);
	keytemp = kinp(0x61); koutp(0x61,keytemp|128); koutp(0x61,keytemp&127);
	koutp(0x20,0x20);
	if ((readch|1) == 0xe1) { extended = 128; return; }
	if (oldreadch != readch)
	{
		if ((readch&128) == 0)
		{
			keytemp = readch+extended;
			if (!keystatus[keytemp])
			{
				keystatus[keytemp] = 1;
				keyfifo[keyfifoend] = keytemp;
				keyfifoend = ((keyfifoend+1)&(KEYFIFOSIZ-1));
			}
		}
		else
		{
			keytemp = (readch&127)+extended;
			keystatus[keytemp] = 0;
		}
	}
	extended = 0;
}

// El motor llama a esta función mientras dibuja; aquí no hace falta nada.
faketimerhandler()
{
}

// teclas
#define K_ESC 0x01
#define K_ENTER 0x1c
#define K_KPENTER 0x9c
#define K_LCTRL 0x1d
#define K_RCTRL 0x9d
#define K_LSHIFT 0x2a
#define K_RSHIFT 0x36
#define K_SPACE 0x39
#define K_CAPS 0x3a
#define K_R 0x13
#define K_S 0x1f
#define K_N 0x31
#define K_W 0x11
#define K_A 0x1e
#define K_D 0x20
#define K_E 0x12
#define K_Z 0x2c
#define K_O 0x18
#define K_L 0x26
#define K_COMMA 0x33
#define K_PERIOD 0x34
#define K_UP 0xc8
#define K_DOWN 0xd0
#define K_LEFT 0xcb
#define K_RIGHT 0xcd
#define K_KUP 0x48
#define K_KDOWN 0x50
#define K_KLEFT 0x4b
#define K_KRIGHT 0x4d
#define K_PGUP 0xc9
#define K_PGDN 0xd1
#define K_HOME 0xc7
#define K_C 0x2e

static int readkey(void)           // la siguiente tecla pulsada, 0 si no hay
{
	int k;
	if (keyfifoplc == keyfifoend) return 0;
	k = (unsigned char)keyfifo[keyfifoplc];
	keyfifoplc = ((keyfifoplc+1)&(KEYFIFOSIZ-1));
	return k;
}

static void flushkeys(void) { keyfifoplc = keyfifoend; }

// --------------------------------------------------------------------- texto con la fuente del juego
static char fontchars[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,:;!?-+/()'\"%ÑÁÉÍÓÚÜ¡¿=_<>*#";
static short fontmap[256];

static void initfont(void)
{
	long i;
	unsigned char lower[] = "ñáéíóúü", upper[] = "ÑÁÉÍÓÚÜ";
	char *p;
	for(i=0;i<256;i++) fontmap[i] = -1;
	for(i=0;fontchars[i];i++) fontmap[(unsigned char)fontchars[i]] = (short)i;
	for(i='a';i<='z';i++) fontmap[i] = fontmap[i-32];
	for(i=0;lower[i];i++)
	{
		p = strchr(fontchars,upper[i]);
		if (p) fontmap[lower[i]] = (short)(p-fontchars);
	}
}

static long textwidth(char *s) { return strlen(s)*6; }

// dibuja s en coordenadas de 320x200; center: 1 centra en x
static void drawtext(long x, long y, char *s, char white, char center)
{
	long i, c;
	if (center) x -= textwidth(s)>>1;
	for(i=0;s[i];i++,x+=6)
	{
		c = fontmap[(unsigned char)s[i]];
		if (c <= 0) continue;
		rotatesprite(x<<16,y<<16,65536L,0,(white?FONTW:FONT)+c,0,0,2+8+16,0L,0L,xdim-1L,ydim-1L);
	}
}

// --------------------------------------------------------------------- estado del juego
static long posx, posy, posz, horiz, hvel;
static long eyeh = EYEHEIGHT;      // altura de los ojos: baja al agacharse con Z
static short ang, cursect;
static long startx, starty, startz;
static short startang, startsect;
static long globhiz, globloz, globhihit, globlohit;

static long health, armor, lives, score, record, pieces;
static long kills, numenemies, secrets, numsecrets, levelclock, lockclock, nextlife;
static long firetime, reloadtime, painflash, deadtime, doubletime, raise;
static char message[80];
static long messagetime;

static long sprhp[MAXSPRITES], sprtimer[MAXSPRITES], sprstate[MAXSPRITES], sprcool[MAXSPRITES];
static char sprtype[MAXSPRITES], sprburst[MAXSPRITES];

// --------------------------------------------------------------------- armas
#define NUMWEAPONS 9
#define W_XBOW 1
#define W_PISTOL 2
#define W_SHOT 3
#define W_SHOT2 4
#define W_MG 5
#define W_BAZOOKA 6
#define W_TNT 7
#define W_TESLA 8
#define W_KNIFE 9
#define A_BOLTS 0
#define A_BULLETS 1
#define A_SHELLS 2
#define A_ROCKETS 3
#define A_TNT 4
#define A_CELLS 5
#define NUMAMMO 6
#define KNIFERANGE 340
#define DOUBLETIME (MOVESPERSECOND*30)

static char *weapname[NUMWEAPONS+1] = { "", "BALLESTA", "PISTOLA", "ESCOPETA", "ESCOPETA DE DOS CAÑONES", "AMETRALLADORA", "BAZOKA", "DINAMITA", "TESLA", "CUCHILLO" };
static long wammo[NUMWEAPONS+1]    = { 0, A_BOLTS, A_BULLETS, A_SHELLS, A_SHELLS, A_BULLETS, A_ROCKETS, A_TNT, A_CELLS, -1 };   // el cuchillo no gasta nada
static long wmagsize[NUMWEAPONS+1] = { 0, 8, 12, 1, 2, 30, 1, 0, 0, 0 };    // 0: se usa directamente la reserva
static long wrate[NUMWEAPONS+1]    = { 0, 18, 9, 28, 36, 4, 45, 40, 1, 14 };   // el tesla, sin cadencia: una descarga en cada movimiento  // movimientos entre disparos
static long wreload[NUMWEAPONS+1]  = { 0, 60, 40, 30, 45, 70, 60, 0, 0, 0 };
static long wdamage[NUMWEAPONS+1]  = { 0, 34, 20, 9, 9, 14, 0, 0, 4, 0 };
static long wpellets[NUMWEAPONS+1] = { 0, 1, 1, 7, 14, 1, 0, 0, 1, 1 };
static long wspread[NUMWEAPONS+1]  = { 0, 0, 6, 50, 80, 20, 0, 0, 4, 0 };   // en unidades de ángulo (2048 = vuelta)
static long wvx[NUMWEAPONS+1] = { 0, WVX1, WVX2, WVX3, WVX4, WVX5, WVX6, WVX7, WVX8, WVX9 };
static long wvy[NUMWEAPONS+1] = { 0, WVY1, WVY2, WVY3, WVY4, WVY5, WVY6, WVY7, WVY8, WVY9 };
static long wdrop[NUMWEAPONS+1] = { 0, 42, 18, 16, 16, 16, 16, 24, 16, 12 };   // cuánto se baja cada arma por debajo del borde
static long ammomax[NUMAMMO] = { 99, 200, 50, 20, 10, 200 };
static long ammogive[NUMAMMO] = { 12, 30, 8, 3, 3, 50 };          // lo que da una caja de munición
static long weapgive[NUMWEAPONS+1] = { 0, 8, 24, 6, 8, 60, 2, 3, 100, 0 };   // munición que trae el arma
static char *ammoname[NUMAMMO] = { "FLECHAS", "BALAS", "CARTUCHOS", "COHETES", "CARTUCHOS DE DINAMITA", "DE CARGA" };
// teclas 1 a 9: cuchillo, ballesta, pistola, escopeta, dos cañones, ametralladora, bazoka, dinamita, tesla
static long slotweap[10] = { 0, W_KNIFE, W_XBOW, W_PISTOL, W_SHOT, W_SHOT2, W_MG, W_BAZOOKA, W_TNT, W_TESLA };
static long weapslot[NUMWEAPONS+1] = { 0, 2, 3, 4, 5, 6, 7, 8, 9, 1 };
static long teslaon, teslashot, teslabolt;        // el zumbido suena; se ha disparado en este movimiento; frames de rayo

static long have[NUMWEAPONS+1], magv[NUMWEAPONS+1], ammov[NUMAMMO], curweap, wantweap;

// estados de los sprites que se mueven
#define ST_PROJ 7

// enemigos: seis tipos, cada uno con once teselas seguidas a partir de JAILER
// (4 pasos, apuntar, disparar, dolor y 4 de muerte)
#define NUMETYPES 8
#define T_JAILER 0      // monje tenebroso: ballesta
#define T_GUARD 1       // monje gris: pistola
#define T_SOLDIER 2     // monje azul oscuro: escopeta (terrible de cerca)
#define T_GUNNER 3      // soldado de la armada, de camuflaje y con cara de calavera: ametralladora (ráfagas)
#define T_BOMBER 4      // granadero: lanza dinamita
#define T_CAPTAIN 5     // comandante, de camuflaje: bazoka
#define T_LORD 6        // el Señor de la Fortaleza (el jefe del nivel 8): cañón de dos bocas, ráfagas y cohetes
#define T_PIRANHA 7     // solo en el agua: muerde (sus once teselas van aparte, a partir de PIRANHA)
#define EPIC(i,f) ((sprtype[i] == T_PIRANHA ? PIRANHA : JAILER + sprtype[i]*11) + (f))
#define F_AIM 4
#define F_FIRE 5
#define F_PAIN 6
#define F_DIE 7
static long ehp[NUMETYPES]    = { 60, 50, 80, 90, 60, 160, 1600, 24 };
static long eaim[NUMETYPES]   = { 16, 10, 20, 12, 24, 30, 14, 0 };     // lo que tardan en disparar desde que te ven
static long escore[NUMETYPES] = { 100, 100, 150, 200, 150, 400, 5000, 75 };
static char *esound[NUMETYPES] = { "JXBOW", "PISTOL", "SHOTGUN", "MG", "THROW", "ROCKET", "MG", "BITE" };
static short edroppic[NUMETYPES];       // munición que sueltan al morir (se rellena en main)
static short edroplot[NUMETYPES] = { 20, 21, 22, 21, 24, 23, 23, 0 };
static long air = AIRMAX;               // el oxígeno que queda (en movimientos)
static char swimming, underwater, leaping, wetmsg;      // nadando; con la cabeza bajo el agua; saltando fuera del agua
static short boss = -1;                 // el jefe, si lo hay en el nivel
static char bossawake, bossdead;

#define E_WANDER 0
#define E_AIM 1
#define E_FIRE 2
#define E_PAIN 3
#define E_DIE 4

// puertas y animaciones de techos
#define MAXANIM 64
static long *animptr[MAXANIM], animgoal[MAXANIM], animvel[MAXANIM];
static long animcnt;
static long doortime[MAXSECTORS];

static void setmessage(char *s)
{
	strncpy(message,s,79); message[79] = 0;
	messagetime = totalclock + TIMERINTSPERSECOND*3;
}

static void setanim(long *ptr, long goal, long vel)
{
	long i;
	for(i=0;i<animcnt;i++) if (animptr[i] == ptr) break;
	if (i == animcnt) { if (animcnt >= MAXANIM) return; animcnt++; }
	animptr[i] = ptr; animgoal[i] = goal; animvel[i] = vel;
}

static void doanims(void)
{
	long i, j;
	for(i=animcnt-1;i>=0;i--)
	{
		j = *animptr[i];
		if (j < animgoal[i]) j = min(j+animvel[i],animgoal[i]);
		else j = max(j-animvel[i],animgoal[i]);
		*animptr[i] = j;
		if (j == animgoal[i])
		{
			animcnt--;
			animptr[i] = animptr[animcnt]; animgoal[i] = animgoal[animcnt]; animvel[i] = animvel[animcnt];
		}
	}
}

// la z de la superficie del agua en un sector; si está seco, por debajo de todo
static long waterz(short sect)
{
	if (sect < 0 || sector[sect].extra <= 0) return 0x7fffffff;
	return sector[sect].floorz - ((long)sector[sect].extra<<4);
}
static char deepwater(short sect) { return sect >= 0 && sector[sect].extra >= SWIMDEPTH; }

static void addscore(long n)
{
	score += n;
	while (score >= nextlife)
	{
		nextlife += 10000;
		if (lives < MAXLIVES) { lives++; setmessage("¡VIDA EXTRA!"); }
	}
}

// --------------------------------------------------------------------- efectos
static short spawn(short sect, long x, long y, long z, short pic, short stat, char rep)
{
	short i;
	i = insertsprite(sect,stat);
	if (i < 0) return -1;
	sprite[i].x = x; sprite[i].y = y; sprite[i].z = z;
	sprite[i].cstat = 0; sprite[i].picnum = pic;
	sprite[i].shade = sector[sect].floorshade; sprite[i].pal = 0;
	sprite[i].clipdist = 16; sprite[i].xrepeat = rep; sprite[i].yrepeat = rep;
	sprite[i].xoffset = 0; sprite[i].yoffset = 0;
	sprite[i].ang = 0; sprite[i].owner = -1;
	sprite[i].xvel = sprite[i].yvel = sprite[i].zvel = 0;
	sprite[i].lotag = sprite[i].hitag = 0; sprite[i].extra = 0;
	sprtimer[i] = 0;
	return i;
}

static void doeffects(void)
{
	short i, nexti, first, last;
	for(i=headspritestat[ST_EFFECT];i>=0;i=nexti)
	{
		nexti = nextspritestat[i];
		if (sprite[i].picnum >= EXPLO0 && sprite[i].picnum <= EXPLO5) { first = EXPLO0; last = EXPLO5; }
		else if (sprite[i].picnum >= BLOOD0 && sprite[i].picnum <= BLOOD3) { first = BLOOD0; last = BLOOD3; }
		else if (sprite[i].picnum >= ZAP0 && sprite[i].picnum <= ZAP3) { first = ZAP0; last = ZAP3; }
		else if (sprite[i].picnum == BUBBLE)          // sube hasta la superficie
		{
			sprite[i].z -= 160; sprite[i].x += (krand()&7)-3; sprite[i].y += (krand()&7)-3;
			if (++sprtimer[i] > 90 || sprite[i].z < waterz(sprite[i].sectnum)+(8<<4) || sprite[i].z < sector[sprite[i].sectnum].ceilingz) deletesprite(i);
			continue;
		}
		else { first = PUFF0; last = PUFF3; }
		if (++sprtimer[i] >= 4)
		{
			sprtimer[i] = 0;
			if (sprite[i].picnum >= last) { deletesprite(i); continue; }
			sprite[i].picnum++;
		}
		if (first != EXPLO0) sprite[i].z -= 48;
	}
	(void)first;
}

// --------------------------------------------------------------------- sonido (KDMENG de Ken, Sound Blaster)
// los sonidos están en WAVES.KWV (los genera tools/forge); sin tarjeta, KDMENG no suena y ya está
int initsb(char,char,long,char,char,char,char);
int uninitsb(void);
int setears(long,long,long,long);
int wsay(char *,long,long,long);
int wsayfollow(char *,long,long,long *,long *,char);
int setwavevol(long,long);
extern long splc[], swavenum[], numwaves;
extern char instname[][16];

#define MAXVOL 10
static long sfxvol = MAXVOL, musvol = MAXVOL;      // 0..MAXVOL; se cambian en el menú y se guardan en FORT.CFG

static void sndv(char *name, long freq, long vol) { vol = vol*sfxvol/MAXVOL; wsay(name,freq,vol,vol); }
static void snd(char *name) { sndv(name,4096L,255L); }

static void loopvol(char *name, long vol)          // el volumen de un bucle que ya está sonando
{
	long i;
	for(i=numwaves-1;i>=0;i--) if (strnicmp(instname[i],name,16) == 0) { setwavevol(i,vol); break; }
}

static void sndloop(char *name, long freq, long vol)   // empieza un bucle; aunque esté a cero, para poder subirlo luego
{
	wsay(name,freq,max(vol,1L),max(vol,1L));
	if (vol <= 0) loopvol(name,0L);
}

static long nextscare;                 // ya no se usa; sigue aquí porque va en las partidas guardadas
static void sndat(char *name, long x, long y)      // suena en ese punto del mapa (se oye más o menos lejos)
{
	long sx, sy;
	sx = x; sy = y;
	wsayfollow(name,4096L+(krand()&127)-64,256L*sfxvol/MAXVOL,&sx,&sy,0);
}

static void stopsound(char *name)
{
	long i;
	for(i=0;i<16;i++)
		if (splc[i] != 0 && swavenum[i] >= 0 && swavenum[i] < numwaves && strnicmp(instname[swavenum[i]],name,16) == 0)
			splc[i] = 0;
}

// ------------------------------------------------------------ canciones grabadas (ORGANO.RAW, MEMORIA.RAW)
// 8 bits, mono, 22222 Hz. No caben en una onda de KDMENG (524288 muestras como mucho), así que se leen del disco
// a trozos: la onda STREAM es un bucle de RINGSIZ muestras y pumpsong() va escribiendo por delante de lo que suena.
#define RINGSIZ 131072L                // unos 6 segundos; potencia de 2, igual que en tools/forge/Sounds.cs
#define SONGCHUNK 8192L
#define SONGFREQ 8192L                 // 4096 = 11025 Hz
extern long soff[], wavoffs[], repleng[];
static int songfil = -1;
static long songwave, songvol, songtotal, songplayed, songwritten, songpos;

static long songchannel(void)
{
	long i;
	for(i=0;i<16;i++) if (splc[i] < 0 && swavenum[i] == songwave) return i;
	return -1;
}

static void fillsong(long most)        // lee como mucho most trozos
{
	char *ring = (char *)wavoffs[songwave];
	long n;
	if (songwritten < songplayed)      // el disco no ha llegado a tiempo: se sigue por donde va el sonido
	{
		songwritten = (songplayed+SONGCHUNK-1)&~(SONGCHUNK-1);
		lseek(songfil,min(songwritten,songtotal),SEEK_SET);
	}
	while (most-- > 0 && songwritten-songplayed <= RINGSIZ-2*SONGCHUNK)
	{
		n = (songwritten < songtotal) ? read(songfil,ring+(songwritten&(RINGSIZ-1)),SONGCHUNK) : 0;
		if (n < 0) n = 0;
		if (n < SONGCHUNK) memset(ring+(songwritten&(RINGSIZ-1))+n,128,SONGCHUNK-n);
		songwritten += SONGCHUNK;
	}
}

static void stopsong(void)             // calla la canción
{
	if (songfil < 0) return;
	close(songfil); songfil = -1;
	stopsound("STREAM");
}

static void playsong(char *name, long vol, long start)   // suena una vez, desde la muestra start (redondeada al bucle)
{
	long i;
	stopsong();
	for(songwave=numwaves-1;songwave>=0;songwave--) if (stricmp(instname[songwave],"STREAM") == 0) break;
	if (songwave < 0 || repleng[songwave] != RINGSIZ) return;
	if ((songfil = open(name,O_BINARY|O_RDONLY)) == -1) return;
	songtotal = filelength(songfil); songvol = vol;
	songplayed = songwritten = start&~(RINGSIZ-1); songpos = 0;
	if (songplayed >= songtotal) { close(songfil); songfil = -1; return; }
	lseek(songfil,songplayed,SEEK_SET);
	fillsong(RINGSIZ/SONGCHUNK);
	sndloop("STREAM",SONGFREQ,vol*musvol/MAXVOL);
	if ((i = songchannel()) < 0) { close(songfil); songfil = -1; }     // sin tarjeta de sonido
}

static void pumpsong(void)             // hay que llamarla a menudo (lo hace flip)
{
	long ch, pos;
	if (songfil < 0) return;
	if ((ch = songchannel()) < 0)      // otro sonido le ha quitado el canal: se retoma donde iba
	{
		sndloop("STREAM",SONGFREQ,songvol*musvol/MAXVOL);
		if ((ch = songchannel()) < 0) return;
		_disable();
		soff[ch] = wavoffs[songwave]+RINGSIZ; splc[ch] = -((RINGSIZ-songpos)<<12);
		_enable();
	}
	_disable();
	pos = soff[ch]+(splc[ch]>>12)-wavoffs[songwave];
	_enable();
	songplayed += (pos-songpos)&(RINGSIZ-1);
	songpos = pos&(RINGSIZ-1);
	if (songplayed >= songtotal) stopsong(); else fillsong(2);
}

static void flip(void)                 // enseña lo dibujado y, de paso, alimenta la canción
{
	nextpage();
	pumpsong();
}

// --------------------------------------------------------------------- daño
static long dist2d(long dx, long dy) { return ksqrt(dx*dx+dy*dy); }

static void unlockexit(void);

static void killenemy(short i)
{
	short j;
	sprstate[i] = E_DIE; sprtimer[i] = 0;
	sprite[i].picnum = EPIC(i,F_DIE);
	sprite[i].cstat &= ~(1|256);
	sndat(sprtype[i] == T_PIRANHA ? "KNIFEHIT" : "JDEATH",sprite[i].x,sprite[i].y);
	kills++;
	addscore(escore[sprtype[i]]);
	if (sprtype[i] == T_LORD)              // cae el jefe: se hunde entre explosiones y, con las cuatro piezas, se abre el portón
	{
		for(j=0;j<4;j++) spawn(sprite[i].sectnum,sprite[i].x+(krand()&255)-128,sprite[i].y+(krand()&255)-128,sprite[i].z-((krand()&511)<<4),EXPLO0,ST_EFFECT,48);
		sndat("EXPLODE",sprite[i].x,sprite[i].y);
		bossdead = 1;
		if (pieces >= 4) unlockexit(); else setmessage("¡EL SEÑOR DE LA FORTALEZA HA CAÍDO!");
	}
	// sueltan la munición de su arma (los monjes, solo a veces)
	if (sprtype[i] != T_PIRANHA && (sprtype[i] != T_JAILER || (krand()&1)))
	{
		j = spawn(sprite[i].sectnum,sprite[i].x+(krand()&63)-32,sprite[i].y+(krand()&63)-32,sprite[i].z,edroppic[sprtype[i]],ST_PICKUP,15);
		if (j >= 0) sprite[j].lotag = edroplot[sprtype[i]];
	}
}

static void hurtenemy(short i, long dmg)
{
	if (sprstate[i] == E_DIE) return;
	sprhp[i] -= dmg;
	if (sprhp[i] <= 0) { killenemy(i); return; }
	if (sprtype[i] == T_LORD)              // el jefe no se encoge de dolor: solo se enfada
	{
		if (sprstate[i] == E_WANDER) { sprstate[i] = E_AIM; sprtimer[i] = eaim[T_LORD]; sprite[i].picnum = EPIC(i,F_AIM); }
		if ((krand()&15) == 0) sndat("JPAIN",sprite[i].x,sprite[i].y);
		return;
	}
	if (sprtype[i] == T_PIRANHA) { sprburst[i] = 20; sprite[i].ang = krand()&2047; return; }      // huye un momento
	sprstate[i] = E_PAIN; sprtimer[i] = 8;
	sprite[i].picnum = EPIC(i,F_PAIN);
	if ((krand()&3) == 0) sndat("JPAIN",sprite[i].x,sprite[i].y);
	sprite[i].ang = getangle(posx-sprite[i].x,posy-sprite[i].y);
}

static char devmode;                  // modo desarrollador (menú de ESC): todas las armas, munición sin fin e invencible

static void hurtplayer(long dmg)
{
	long a;
	if (health <= 0) return;
	if (devmode) { painflash = 2; return; }   // invencible: solo el destello rojo
	if (armor > 0)          // el escudo para dos tercios del golpe
	{
		a = min(armor,(dmg*2)/3);
		armor -= a; dmg -= a;
	}
	health -= dmg;
	painflash = 5;
	if (health <= 0) { health = 0; deadtime = 1; snd("PDEATH"); setmessage("HAS CAÍDO"); }
	else snd("PHURT");
}

static void drown(long dmg)            // lo que quita la falta de aire: el escudo no sirve de nada
{
	if (health <= 0 || devmode) return;
	health -= dmg;
	if (health <= 0) { health = 0; deadtime = 1; snd("PDEATH"); setmessage("TE HAS AHOGADO"); }
}

static void explode(long x, long y, long z, short sect, long radius, long dmg, int hurtme)
{
	short i, nexti;
	long d, eyez;
	spawn(sect,x,y,z+(96<<4),EXPLO0,ST_EFFECT,64);
	sndat("EXPLODE",x,y);
	for(i=headspritestat[ST_ENEMY];i>=0;i=nexti)
	{
		nexti = nextspritestat[i];
		if (sprstate[i] == E_DIE) continue;
		d = dist2d(sprite[i].x-x,sprite[i].y-y);
		if (d >= radius) continue;
		eyez = sprite[i].z - ((sprtype[i] == T_PIRANHA ? 16 : 256)<<4);
		if (!cansee(x,y,z-(16<<4),sect,sprite[i].x,sprite[i].y,eyez,sprite[i].sectnum)) continue;
		if (!hurtme && sprtype[i] != T_LORD) killenemy(i);          // tu bazuca: mata de una (al jefe, solo le hace mucho daño)
		else if (!hurtme) hurtenemy(i,260L);
		else hurtenemy(i,dmg*(radius-d)/radius + 10);
	}
	d = dist2d(posx-x,posy-y);
	if (hurtme && d < radius && cansee(x,y,z-(16<<4),sect,posx,posy,posz,cursect))
		hurtplayer((dmg*(radius-d)/radius)>>1);
}

// --------------------------------------------------------------------- disparos
static void hitscanshot(long dang, long dz, long dmg)
{
	short hitsect, hitwall, hitsprite, a;
	long hitx, hity, hitz, vx, vy, vz;

	a = (short)((ang+dang)&2047);
	vx = sintable[(a+512)&2047];
	vy = sintable[a];
	vz = (100-horiz+AIMDOWN)*2000 + dz;
	hitscan(posx,posy,posz,cursect,vx,vy,vz,&hitsect,&hitwall,&hitsprite,&hitx,&hity,&hitz,CLIPMASK1);
	if (hitsect < 0) return;
	if (hitsprite >= 0 && sprite[hitsprite].statnum == ST_ENEMY)
	{
		spritetype *e = &sprite[hitsprite];
		long top = e->z - (((long)tilesizy[e->picnum]*e->yrepeat)<<2);
		spawn(hitsect,hitx,hity,hitz,curweap == W_TESLA ? ZAP0 : BLOOD0,ST_EFFECT,24);
		if (curweap == W_TESLA && (levelclock&7) == 0) sndat("ZAP",hitx,hity);
		// en la cabeza (el tercio de arriba del dibujo) muere cualquiera de un solo disparo
		if (sprtype[hitsprite] == T_LORD) { hurtenemy(hitsprite,hitz < top + (e->z-top)*3/10 ? dmg*3 : dmg); return; }   // al jefe, la cabeza le duele el triple
		if (sprtype[hitsprite] != T_PIRANHA && sprstate[hitsprite] != E_DIE && hitz < top + (e->z-top)*3/10)
		{
			killenemy(hitsprite);
			snd("HEADSHOT");
			setmessage("¡EN LA CABEZA!");
			addscore(50);
			return;
		}
		hurtenemy(hitsprite,dmg);
		return;
	}
	hitx -= (vx>>9); hity -= (vy>>9);
	updatesector(hitx,hity,&hitsect);
	if (hitsect >= 0) spawn(hitsect,hitx,hity,hitz+(8<<4),curweap == W_TESLA ? ZAP0 : PUFF0,ST_EFFECT,curweap == W_TESLA ? 16 : 20);
	if (curweap == W_XBOW) sndat("BOLTHIT",hitx,hity);
	if (curweap == W_TESLA && (levelclock&7) == 0) sndat("ZAP",hitx,hity);
}

// el cuchillo: un tajo a lo que tengas delante, a un paso; cualquiera cae de dos o tres cuchilladas
static void knifestab(void)
{
	short hitsect, hitwall, hitsprite;
	long hitx, hity, hitz, vx, vy, vz, d;

	firetime = wrate[W_KNIFE];
	if (doubletime > 0) firetime >>= 1;
	snd("KNIFE");
	vx = sintable[(ang+512)&2047];
	vy = sintable[ang&2047];
	vz = (100-horiz+AIMDOWN)*2000;
	hitscan(posx,posy,posz,cursect,vx,vy,vz,&hitsect,&hitwall,&hitsprite,&hitx,&hity,&hitz,CLIPMASK1);
	if (hitsect < 0 || dist2d(hitx-posx,hity-posy) > KNIFERANGE) return;
	if (hitsprite >= 0 && sprite[hitsprite].statnum == ST_ENEMY)
	{
		if (sprstate[hitsprite] == E_DIE) return;
		spawn(hitsect,hitx,hity,hitz,BLOOD0,ST_EFFECT,28);
		sndat("KNIFEHIT",hitx,hity);
		d = sprtype[hitsprite] == T_LORD ? 45 : sprtype[hitsprite] == T_PIRANHA ? 30 : ehp[sprtype[hitsprite]]*(40+krand()%16)/100 + 1;    // del 40 al 55 % de su vida (al jefe, 45)
		if (doubletime > 0) d <<= 1;
		hurtenemy(hitsprite,d);
		return;
	}
	if (hitsprite >= 0) return;
	hitx -= (vx>>9); hity -= (vy>>9);
	updatesector(hitx,hity,&hitsect);
	if (hitsect >= 0) spawn(hitsect,hitx,hity,hitz+(8<<4),PUFF0,ST_EFFECT,14);
	sndat("KNIFEWALL",hitx,hity);
}

static void launch(short pic, long speed, long zvel, long fuse)
{
	short i;
	i = spawn(cursect,posx,posy,posz+(48<<4),pic,ST_PROJ,pic == ROCKET ? 24 : 20);
	if (i < 0) return;
	sprite[i].xvel = (short)((sintable[(ang+512)&2047]*speed)>>14);
	sprite[i].yvel = (short)((sintable[ang&2047]*speed)>>14);
	sprite[i].zvel = (short)(((100-horiz+AIMDOWN)*speed*2) + zvel);
	sprite[i].ang = ang;
	sprtimer[i] = fuse;
}

static void doprojectiles(void)
{
	short i, nexti, j, dasect;
	long daz, cz, fz, ch, fh, hit;
	spritetype *spr;

	for(i=headspritestat[ST_PROJ];i>=0;i=nexti)
	{
		nexti = nextspritestat[i];
		spr = &sprite[i];
		dasect = spr->sectnum;
		daz = spr->z;
		hit = clipmove(&spr->x,&spr->y,&daz,&dasect,((long)spr->xvel)<<14,((long)spr->yvel)<<14,32L,(4<<4),(4<<4),CLIPMASK1);
		if (dasect >= 0 && dasect != spr->sectnum) changespritesect(i,dasect);
		spr->z += spr->zvel;
		getzrange(spr->x,spr->y,spr->z,spr->sectnum,&cz,&ch,&fz,&fh,32L,CLIPMASK0);
		if (spr->picnum == ROCKET)
		{
			// el cohete revienta al chocar o al pasar junto a un enemigo (o junto a ti, si es de un capitán)
			if (hit == 0 && spr->z > cz && spr->z < fz)
			{
				if (spr->owner >= 0)
				{
					if (health > 0 && dist2d(posx-spr->x,posy-spr->y) < 180 && spr->z > posz-(64<<4) && spr->z < posz+eyeh+(16<<4)) hit = 1;
				}
				else
					for(j=headspritestat[ST_ENEMY];j>=0;j=nextspritestat[j])
						if (sprstate[j] != E_DIE && dist2d(sprite[j].x-spr->x,sprite[j].y-spr->y) < 160
							 && spr->z > sprite[j].z-(560<<4) && spr->z < sprite[j].z) { hit = 1; break; }
			}
			if (hit != 0 || spr->z <= cz || spr->z >= fz)
			{
				spr->z = max(min(spr->z,fz-(32<<4)),cz+(32<<4));
				explode(spr->x,spr->y,spr->z,spr->sectnum,spr->owner >= 0 ? 800L : 1100L,spr->owner >= 0 ? (sprtype[spr->owner] == T_LORD ? 60L : 100L) : doubletime > 0 ? 260L : 130L,
					spr->owner >= 0);   // tu propio bazuca no te hace daño
				deletesprite(i);
			}
		}
		else     // dinamita: vuela, cae y estalla cuando se acaba la mecha
		{
			spr->zvel += 40;
			if (hit != 0) { spr->xvel = -spr->xvel>>1; spr->yvel = -spr->yvel>>1; }
			if (spr->z >= fz) { spr->z = fz; spr->zvel = 0; spr->xvel = spr->xvel*3/4; spr->yvel = spr->yvel*3/4; }
			if (spr->z <= cz) { spr->z = cz+1; spr->zvel = 0; }
			if (--sprtimer[i] <= 0)
			{
				explode(spr->x,spr->y,spr->z,spr->sectnum,spr->owner >= 0 ? 800L : 1400L,spr->owner >= 0 ? 110L : doubletime > 0 ? 300L : 150L,1);
				deletesprite(i);
			}
		}
	}
}

static long canfire(void)
{
	if (curweap == W_KNIFE) return 1;
	if (wmagsize[curweap] == 0) return ammov[wammo[curweap]] > 0;
	return magv[curweap] > 0;
}

static void startreload(void)
{
	if (wmagsize[curweap] == 0 || reloadtime > 0) return;
	if (magv[curweap] >= wmagsize[curweap] || ammov[wammo[curweap]] <= 0) return;
	reloadtime = wreload[curweap];
	snd("RELOAD");
}

static void fire(void)
{
	long k, dmg;
	if (firetime > 0 || reloadtime > 0 || raise > 0) return;
	if (!canfire())
	{
		if (wmagsize[curweap] > 0 && ammov[wammo[curweap]] > 0) startreload();
		else { snd("EMPTY"); setmessage("¡SIN MUNICIÓN!"); firetime = 12; }
		return;
	}
	if (curweap == W_KNIFE) { knifestab(); return; }
	if (wmagsize[curweap] == 0) ammov[wammo[curweap]]--; else magv[curweap]--;
	firetime = wrate[curweap];
	if (doubletime > 0 && firetime > 1) firetime = max(firetime>>1,2);
	dmg = wdamage[curweap]; if (doubletime > 0) dmg <<= 1;
	switch(curweap)
	{
	case W_XBOW: snd("XBOW"); break;
	case W_PISTOL: snd("PISTOL"); break;
	case W_SHOT: snd("SHOTGUN"); break;
	case W_SHOT2: sndv("SHOTGUN",3400L,255L); break;
	case W_MG: sndv("MG",4096L+(krand()&255)-128,220L); break;
	case W_BAZOOKA: snd("ROCKET"); break;
	case W_TNT: snd("THROW"); snd("FUSE"); break;
	case W_TESLA: if (!teslaon) { sndloop("TESLA",4096L,220L*sfxvol/MAXVOL); teslaon = 1; } teslashot = 1; teslabolt = 2; break;
	}
	switch(curweap)
	{
	case W_BAZOOKA: launch(ROCKET,80,0,0); break;
	case W_TNT: launch(TNTFLY,40,-700,MOVESPERSECOND*2); break;
	default:
		for(k=0;k<wpellets[curweap];k++)
		{
			if (wspread[curweap] == 0) hitscanshot(0,0,dmg+(krand()&7));
			else hitscanshot((krand()%(wspread[curweap]+1))-(wspread[curweap]>>1),(long)((krand()&4095)-2048)*wspread[curweap],dmg);
		}
		break;
	}
	// las escopetas recargan solas tras vaciarse
	if ((curweap == W_SHOT || curweap == W_SHOT2 || curweap == W_BAZOOKA) && magv[curweap] == 0) { reloadtime = wreload[curweap] + firetime; firetime = 0; snd("RELOAD"); }
}

static void doreload(void)
{
	long n, a;
	if (reloadtime <= 0) return;
	if (--reloadtime > 0) return;
	a = wammo[curweap];
	n = min(wmagsize[curweap]-magv[curweap],ammov[a]);
	magv[curweap] += n; ammov[a] -= n;
}

static void selectweapon(long w)
{
	char buf[48];
	if (w < 1 || w > NUMWEAPONS || !have[w] || w == curweap) return;
	curweap = w; reloadtime = 0; firetime = 0; raise = 12;
	snd("WEAPON");
	sprintf(buf,"%s",weapname[w]); setmessage(buf);
}

static void giveweapon(long w)
{
	long a, n;
	char buf[64];
	a = wammo[w];
	if (have[w] && ammov[a] >= ammomax[a]) return;
	n = weapgive[w];
	if (!have[w])
	{
		have[w] = 1;
		if (wmagsize[w] > 0) { magv[w] = min(wmagsize[w],n); n -= magv[w]; }
		ammov[a] = min(ammov[a]+n,ammomax[a]);
		sprintf(buf,"¡%s!",weapname[w]); setmessage(buf);
		curweap = 0; selectweapon(w);
	}
	else
	{
		ammov[a] = min(ammov[a]+n,ammomax[a]);
		sprintf(buf,"+%ld %s",n,ammoname[a]); setmessage(buf);
	}
}

// --------------------------------------------------------------------- carceleros
static void moveenemy(short i, long speed)
{
	long dax, day, daz, cz, fz, ch, fh;
	long ox, oy;
	short dasect, cs;
	spritetype *spr;

	spr = &sprite[i];
	ox = spr->x; oy = spr->y;
	dax = (long)sintable[(spr->ang+512)&2047]*speed;
	day = (long)sintable[spr->ang&2047]*speed;
	dasect = spr->sectnum;
	daz = spr->z - (256<<4);
	cs = spr->cstat; spr->cstat &= ~1;
	if (clipmove(&spr->x,&spr->y,&daz,&dasect,dax,day,((long)spr->clipdist)<<2,(256<<4),(160<<4),CLIPMASK0) != 0)
		sprcool[i] = 0;    // chocó: buscará otra dirección
	if (deepwater(dasect) && !deepwater(spr->sectnum)) { spr->x = ox; spr->y = oy; dasect = spr->sectnum; sprcool[i] = 0; }   // no saben nadar
	if (dasect >= 0 && dasect != spr->sectnum) changespritesect(i,dasect);
	getzrange(spr->x,spr->y,spr->z-(256<<4),spr->sectnum,&cz,&ch,&fz,&fh,((long)spr->clipdist)<<2,CLIPMASK0);
	spr->cstat = cs;
	spr->z = fz;
}

static long hitroll(long d, long base, long div, long lo)   // ¿acierta un disparo a la distancia d?
{
	long chance = base - d/div;
	if (chance < lo) chance = lo;
	return (krand()&255) < chance;
}

// cuánto se desvía un proyectil: la mitad de las veces sale bien dirigido y la otra mitad, claramente a un lado
static short wildaim(long side)
{
	long a;
	if (krand()&256) return (short)((krand()&31)-16);
	a = side + (krand()%110);
	return (short)((krand()&256) ? a : -a);
}

// lanza un proyectil (cohete o dinamita) desde el enemigo i hacia ti
static void enemylaunch(short i, long d)
{
	spritetype *spr = &sprite[i];
	short j, a, off = wildaim(90L);
	long speed, sz, tz, t;
	a = (short)((getangle(posx-spr->x,posy-spr->y)+off)&2047);
	sz = spr->z - (400<<4);
	tz = posz + eyeh;                    // tus pies
	if (sprtype[i] == T_CAPTAIN)
	{
		speed = 40; tz = posz + (160<<4);
		j = spawn(spr->sectnum,spr->x+((sintable[(a+512)&2047]*190)>>14),spr->y+((sintable[a]*190)>>14),sz,ROCKET,ST_PROJ,24);
		if (j < 0) return;
		sprite[j].zvel = (short)max(min((tz-sz)*speed/max(d,1),2000),-2000);
	}
	else
	{
		// la dinamita vuela unos 35 movimientos; la velocidad sale de la distancia
		t = 35;
		speed = max(min(d/t + (klabs((long)off) > 20 ? 32 : 0),90),8);     // la mal lanzada, además, se pasa de largo
		j = spawn(spr->sectnum,spr->x+((sintable[(a+512)&2047]*170)>>14),spr->y+((sintable[a]*170)>>14),sz,TNTFLY,ST_PROJ,20);
		if (j < 0) return;
		sprite[j].zvel = (short)max(min((tz-sz-40*t*(t+1)/2)/t,0),-1400);
		sprtimer[j] = 50;
	}
	sprite[j].xvel = (short)((sintable[(a+512)&2047]*speed)>>14);
	sprite[j].yvel = (short)((sintable[a]*speed)>>14);
	sprite[j].ang = a;
	sprite[j].owner = i;
}

// el jefe: una andanada de tres cohetes en abanico
static void lordrockets(short i, long d)
{
	spritetype *spr = &sprite[i];
	short j, a, k, off = wildaim(150L);
	long sz, tz;
	sndat("ROCKET",spr->x,spr->y);
	for(k=-1;k<=1;k++)
	{
		a = (getangle(posx-spr->x,posy-spr->y) + k*70 + off)&2047;
		sz = spr->z - (560<<4); tz = posz + (160<<4);
		j = spawn(spr->sectnum,spr->x+((sintable[(a+512)&2047]*260)>>14),spr->y+((sintable[a]*260)>>14),sz,ROCKET,ST_PROJ,30);
		if (j < 0) return;
		sprite[j].zvel = (short)max(min((tz-sz)*44/max(d,1),2000),-2000);
		sprite[j].xvel = (short)((sintable[(a+512)&2047]*44)>>14);
		sprite[j].yvel = (short)((sintable[a]*44)>>14);
		sprite[j].ang = a;
		sprite[j].owner = i;
	}
}

// el disparo del enemigo i cuando sale de apuntar; todos pueden fallar, también de cerca (la escopeta, con el tiro entero)
static void enemyattack(short i, long d)
{
	long k;
	sndat(esound[sprtype[i]],sprite[i].x,sprite[i].y);
	switch(sprtype[i])
	{
	case T_JAILER:  if (hitroll(d,140,25,12)) hurtplayer(5+(krand()%6)); break;
	case T_GUARD:   if (hitroll(d,140,25,10)) hurtplayer(4+(krand()&3)); break;
	case T_SOLDIER: if (hitroll(d,150,25,8)) for(k=0;k<6;k++) if (hitroll(d,170,20,30)) hurtplayer(3+(krand()%3)); break;
	case T_GUNNER:  if (hitroll(d,90,30,6)) hurtplayer(3+(krand()%3)); break;
	case T_LORD:    if (sprburst[i] == 8 || sprburst[i] == 3) lordrockets(i,d); else if (hitroll(d,130,30,14)) hurtplayer(4+(krand()%4)); break;
	default:        enemylaunch(i,d); break;
	}
}

// las pirañas: rondan a media agua y, si te metes en ella, van a por ti; muerden, se apartan y vuelven
static void dopiranha(short i)
{
	spritetype *spr = &sprite[i];
	long d, wz, tz, lo, hi, ox, oy, daz, speed = 7;
	short a, dasect;
	char prey;

	wz = waterz(spr->sectnum);
	lo = max(wz,sector[spr->sectnum].ceilingz) + (90<<4); hi = sector[spr->sectnum].floorz - (24<<4);     // la z es la de la panza
	d = dist2d(posx-spr->x,posy-spr->y);
	prey = health > 0 && d < 3600 && sector[cursect].extra > 0 && posz+eyeh > waterz(cursect)+(40<<4)
		&& cansee(spr->x,spr->y,spr->z-(40<<4),spr->sectnum,posx,posy,max(posz,waterz(cursect)+(16<<4)),cursect);
	if (sprtimer[i] > 0) sprtimer[i]--;
	if (sprburst[i] > 0) { sprburst[i]--; speed = 16; tz = spr->z; }                // se aparta tras morder o si la hieren
	else if (prey)
	{
		speed = 22;
		a = (short)(((getangle(posx-spr->x,posy-spr->y)-spr->ang+1024)&2047)-1024);
		spr->ang = (short)((spr->ang+max(min(a,130),-130))&2047);
		tz = posz+(110<<4);
		if (d < 210) speed = 4;
		if (d < 230 && klabs(spr->z-(30<<4)-(posz+(80<<4))) < (260<<4) && sprtimer[i] <= 0)
		{
			sndat("BITE",spr->x,spr->y);
			spawn(spr->sectnum,(posx+spr->x)>>1,(posy+spr->y)>>1,spr->z,BLOOD0,ST_EFFECT,20);
			hurtplayer(3+(krand()&3));
			sprtimer[i] = 64; sprburst[i] = 26;
			spr->ang = (short)((spr->ang+700+(krand()&511))&2047);
		}
	}
	else
	{
		tz = spr->z + ((sintable[(lockclock*2+i*300)&2047])>>9);
		if (--sprcool[i] <= 0) { spr->ang = krand()&2047; sprcool[i] = 40+(krand()&63); }
	}
	spr->z += max(min(tz-spr->z,140L),-140L);
	spr->z = max(min(spr->z,hi),lo);
	ox = spr->x; oy = spr->y; daz = spr->z - (20<<4); dasect = spr->sectnum;
	if (clipmove(&spr->x,&spr->y,&daz,&dasect,(long)sintable[(spr->ang+512)&2047]*speed,(long)sintable[spr->ang&2047]*speed,64L,(24<<4),(8<<4),CLIPMASK0) != 0
		&& !prey) sprcool[i] = 0;
	if (!deepwater(dasect)) { spr->x = ox; spr->y = oy; spr->ang = krand()&2047; }      // del agua no sale
	else if (dasect != spr->sectnum) changespritesect(i,dasect);
	spr->picnum = sprtimer[i] > 52 ? EPIC(i,F_FIRE) : prey && d < 700 && (lockclock&32) ? EPIC(i,F_AIM) : EPIC(i,((lockclock>>4)+i)&3);
	a = (short)((spr->ang-getangle(spr->x-posx,spr->y-posy))&2047);                 // de perfil, hacia donde nada
	if (a < 1024) spr->cstat &= ~4; else spr->cstat |= 4;
}

static void doenemies(void)
{
	short i, nexti;
	long d, sees, eyez;
	spritetype *spr;

	for(i=headspritestat[ST_ENEMY];i>=0;i=nexti)
	{
		nexti = nextspritestat[i];
		spr = &sprite[i];
		if (sprstate[i] == E_DIE)
		{
			if (sprtype[i] == T_PIRANHA) spr->z = max(spr->z-(14<<4),max(waterz(spr->sectnum),sector[spr->sectnum].ceilingz)+(30<<4));    // flota panza arriba
			if (++sprtimer[i] >= 6)
			{
				sprtimer[i] = 0;
				if (spr->picnum < EPIC(i,F_DIE+3)) spr->picnum++;
				if (spr->picnum == EPIC(i,F_DIE+3)) { spr->xrepeat = spr->yrepeat = (sprtype[i] == T_LORD ? 44 : sprtype[i] == T_PIRANHA ? 20 : 26); changespritestat(i,ST_CORPSE); }
			}
			continue;
		}
		if (sprtype[i] == T_PIRANHA) { dopiranha(i); continue; }
		d = dist2d(posx-spr->x,posy-spr->y);
		eyez = spr->z - (tilesizy[JAILER]*spr->yrepeat<<2) + (64<<4);
		sees = (health > 0) && d < (underwater ? 700 : 9000) && cansee(spr->x,spr->y,eyez,spr->sectnum,posx,posy,posz,cursect);

		switch(sprstate[i])
		{
		case E_PAIN:
			if (--sprtimer[i] <= 0) { sprstate[i] = E_AIM; sprtimer[i] = eaim[sprtype[i]]*3/4; spr->picnum = EPIC(i,F_AIM); }
			break;
		case E_AIM:
			spr->ang = getangle(posx-spr->x,posy-spr->y);
			if (!sees) { sprstate[i] = E_WANDER; sprcool[i] = 20; break; }
			if (--sprtimer[i] <= 0)
			{
				sprstate[i] = E_FIRE; sprtimer[i] = 6; spr->picnum = EPIC(i,F_FIRE);
				sprburst[i] = sprtype[i] == T_GUNNER ? 5 : sprtype[i] == T_LORD ? 8 : 0;      // el artillero y el jefe disparan en ráfagas
				if (sprtype[i] == T_LORD && !bossawake) { bossawake = 1; sndat("JALERT",spr->x,spr->y); }
				enemyattack(i,d);
			}
			break;
		case E_FIRE:
			if (sprburst[i] > 0 && (sprtimer[i]&1) == 0 && sees)
			{
				spr->ang = getangle(posx-spr->x,posy-spr->y);
				spr->picnum = (sprburst[i]&1) ? EPIC(i,F_FIRE) : EPIC(i,F_AIM);
				if (sprtimer[i] <= 2) { sprburst[i]--; sprtimer[i] = 6; enemyattack(i,d); }
			}
			if (--sprtimer[i] <= 0)
			{
				sprstate[i] = E_WANDER; spr->picnum = EPIC(i,0);
				sprcool[i] = 30 + (krand()&31);
				sprtimer[i] = 50 + (krand()&63);
			}
			break;
		default:
			if (sprtimer[i] > 0) sprtimer[i]--;
			if (sees && sprtimer[i] <= 0)
			{
				sprstate[i] = E_AIM; sprtimer[i] = eaim[sprtype[i]]; spr->picnum = EPIC(i,F_AIM);
				if ((krand()&3) == 0) sndat("JALERT",spr->x,spr->y);
				spr->ang = getangle(posx-spr->x,posy-spr->y);
				break;
			}
			if (--sprcool[i] <= 0)
			{
				if (sees && (krand()&1)) spr->ang = (getangle(posx-spr->x,posy-spr->y)+(krand()&511)-256)&2047;
				else spr->ang = krand()&2047;
				sprcool[i] = 40 + (krand()&63);
			}
			moveenemy(i,10);
			spr->picnum = EPIC(i,(lockclock>>3)&3);
			break;
		}
	}
}

// --------------------------------------------------------------------- puertas, cofres, secretos y objetos
static void opendoor(short sect)
{
	long goal;
	goal = sector[sect].floorz - ((long)sector[sect].hitag<<4);
	if (sector[sect].ceilingz != goal) snd("DOOR");
	setanim(&sector[sect].ceilingz,goal,256);
	doortime[sect] = MOVESPERSECOND*4;
}

static void doors(void)
{
	short s;
	for(s=0;s<numsectors;s++)
	{
		if (sector[s].lotag != 1 || doortime[s] <= 0) continue;
		if (--doortime[s] > 0) continue;
		if (cursect == s || headspritesect[s] >= 0) { doortime[s] = MOVESPERSECOND; continue; }
		sndat("DOOR",wall[sector[s].wallptr].x,wall[sector[s].wallptr].y);
		setanim(&sector[s].ceilingz,sector[s].floorz,192);
	}
}

static void unlockexit(void)
{
	long i;
	if (boss >= 0 && !bossdead) { snd("PIECE"); setmessage("¡LAS 4 PIEZAS! AHORA, ACABA CON EL SEÑOR DE LA FORTALEZA"); return; }
	for(i=0;i<numwalls;i++)
		if (wall[i].picnum == PORTON) wall[i].picnum = PORTON_OPEN;
	snd("PIECE");
	setmessage("¡EL PORTÓN SE HA ABIERTO!");
}

static void openchest(short i)
{
	char buf[64];
	long k;
	sprite[i].picnum = CHEST_OPEN;
	sprite[i].lotag = 0;
	changespritestat(i,ST_DECOR);
	snd("CHEST");
	pieces++;
	k = wammo[curweap] >= 0 ? wammo[curweap] : A_BOLTS;
	ammov[k] = min(ammov[k]+12,ammomax[k]);
	addscore(250);
	if (pieces >= 4) unlockexit();
	else { sprintf(buf,"PIEZA %ld DE 4  +12 %s",pieces,ammoname[k]); setmessage(buf); }
}

static void use(void)
{
	short nsect, nwall, nspr;
	long ndist;
	short i, best;
	long d, da, bestd;
	char buf[64];

	// cofres: el más cercano que tengas delante (neartag solo los ve a la altura de los ojos)
	best = -1; bestd = 460;
	for(i=headspritestat[ST_CHEST];i>=0;i=nextspritestat[i])
	{
		d = dist2d(sprite[i].x-posx,sprite[i].y-posy);
		da = ((getangle(sprite[i].x-posx,sprite[i].y-posy)-ang+1024)&2047)-1024;
		if (d < bestd && klabs(da) < 360 && klabs(sprite[i].z-(posz+eyeh)) < (384<<4)) { best = i; bestd = d; }
	}
	if (best >= 0) { openchest(best); return; }
	neartag(posx,posy,posz,cursect,ang,&nsect,&nwall,&nspr,&ndist,512L,1);
	if (nsect < 0) return;
	switch(sector[nsect].lotag)
	{
	case 1: opendoor(nsect); break;
	case 2:
		if (pieces >= 4 && boss >= 0 && !bossdead) { snd("LOCKED"); setmessage("EL SEÑOR DE LA FORTALEZA TE CIERRA EL PASO"); }
		else if (pieces >= 4) { if (sector[nsect].ceilingz == sector[nsect].floorz) { snd("PORTON"); setanim(&sector[nsect].ceilingz,sector[nsect].floorz-((long)sector[nsect].hitag<<4),128); } }
		else { snd("LOCKED"); sprintf(buf,"EL PORTÓN ESTÁ SELLADO: FALTAN %ld PIEZAS",4-pieces); setmessage(buf); }
		break;
	case 4:    // pared falsa: se abre y ya no se cierra
		snd("SECRETDR");
		setanim(&sector[nsect].ceilingz,sector[nsect].floorz-((long)sector[nsect].hitag<<4),96);
		sector[nsect].lotag = 0;
		break;
	}
}

static void checksecret(void)
{
	char buf[48];
	if (sector[cursect].lotag != 5) return;
	sector[cursect].lotag = 0;
	secrets++;
	snd("SECRET");
	addscore(500);
	sprintf(buf,"¡ZONA SECRETA! (%ld DE %ld)",secrets,numsecrets); setmessage(buf);
}

static void pickups(void)
{
	short i, nexti;
	long t, a;
	char buf[48];
	for(i=headspritestat[ST_PICKUP];i>=0;i=nexti)
	{
		nexti = nextspritestat[i];
		if (dist2d(posx-sprite[i].x,posy-sprite[i].y) > 200) continue;
		if (klabs(posz+eyeh-sprite[i].z) > (256<<4)) continue;
		t = sprite[i].lotag;
		if (t == 1 || t == 3)                      // poción (+50) y botiquín (+75)
		{
			if (health >= 100) continue;
			health = min(health+(t == 1 ? 50 : 75),100);
			snd("HEALTH");
			setmessage(t == 1 ? "POCIÓN: +50 DE VIDA" : "BOTIQUÍN: +75 DE VIDA");
		}
		else if (t == 4)                           // escudo
		{
			if (armor >= 100) continue;
			armor = 100; snd("SHIELD"); setmessage("¡ESCUDO!");
		}
		else if (t == 5)                           // doblador de armas
		{
			doubletime = DOUBLETIME; snd("POWERUP"); setmessage("¡DOBLADOR! DAÑO Y CADENCIA X2");
		}
		else if (t >= 11 && t <= 10+NUMWEAPONS)    // armas
		{
			a = wammo[t-10];
			if (have[t-10] && ammov[a] >= ammomax[a]) continue;
			giveweapon(t-10);
			snd("PICKUP");
		}
		else if (t >= 20 && t < 20+NUMAMMO)        // munición (25: pila del tesla)
		{
			a = t-20;
			if (ammov[a] >= ammomax[a]) continue;
			ammov[a] = min(ammov[a]+ammogive[a],ammomax[a]);
			snd("PICKUP");
			sprintf(buf,"+%ld %s",ammogive[a],ammoname[a]); setmessage(buf);
		}
		else continue;
		deletesprite(i);
	}
}

// --------------------------------------------------------------------- el jugador
static long fvel, svel, avel;
static char outdoorlevel;          // el nivel es al aire libre (el viento sopla más fuerte)
static char runlock, jumpreq;     // Bloq Mayús: correr siempre; A: saltar
static long stepdist;              // lo andado desde el último paso

// una pisada: suena según el suelo que se pisa; más fuerte corriendo, casi muda agachado
static void footstep(long doubvel)
{
	static char *steps[6][4] =
	{
		{ "STEP1", "STEP2", "STEP3", "STEP4" },         // losa
		{ "GSTEP1", "GSTEP2", "GSTEP3", "GSTEP4" },     // tierra y grava
		{ "WSTEP1", "WSTEP2", "WSTEP3", "WSTEP4" },     // tablas
		{ "HSTEP1", "HSTEP2", "HSTEP3", "HSTEP4" },     // hierba
		{ "MSTEP1", "MSTEP2", "MSTEP3", "MSTEP4" },     // barro
		{ "SWIM1", "SWIM2", "SWIM1", "SWIM2" }          // vadeando
	};
	static long last = -1;
	long n, kind = 0, vol = doubvel >= 4 ? 210 : doubvel >= 2 ? 150 : 80;
	if ((globlohit&49152) == 49152) kind = 2;           // encima de un barril o de un cofre
	else if (sector[cursect].extra > 0) kind = 5;
	else switch(sector[cursect].floorpicnum)
	{
		case FLOOR_DIRT: kind = 1; break;
		case FLOOR_PLANKS: kind = 2; break;
		case FLOOR_GRASS: kind = 3; break;
		case FLOOR_MUD: kind = 4; break;
	}
	do n = krand()&3; while (n == last);
	last = n;
	sndv(steps[kind][n],4096L+(krand()%321)-160,vol);
}

static void playerinput(void)
{
	if (keystatus[K_UP]|keystatus[K_KUP]|keystatus[K_W]) fvel = min(fvel+24,127);
	if (keystatus[K_DOWN]|keystatus[K_KDOWN]|keystatus[K_S]) fvel = max(fvel-24,-128);
	if (keystatus[K_COMMA]) svel = min(svel+24,127);
	if (keystatus[K_PERIOD]) svel = max(svel-24,-128);
	if (keystatus[K_LEFT]|keystatus[K_KLEFT]) avel = max(avel-48,-128);
	if (keystatus[K_RIGHT]|keystatus[K_KRIGHT]) avel = min(avel+48,127);
	if (avel < 0) avel = min(avel+36,0);
	if (avel > 0) avel = max(avel-36,0);
	if (svel < 0) svel = min(svel+6,0);
	if (svel > 0) svel = max(svel-6,0);
	if (fvel < 0) fvel = min(fvel+6,0);
	if (fvel > 0) fvel = max(fvel-6,0);
	if (keystatus[K_PGUP]) horiz = min(horiz+4,180);
	if (keystatus[K_O]) horiz = min(horiz+1,180);      // O: la cámara sube poco a poco
	if (keystatus[K_L]) horiz = max(horiz-1,20);       // L: baja poco a poco
	if (keystatus[K_PGDN]) horiz = max(horiz-4,20);
	if (keystatus[K_HOME]) horiz = 100;
}

// el aire: bajo el agua se gasta, y con él se va también la vida; sin aire, se va muy deprisa. Fuera se recupera enseguida
static void breathe(void)
{
	static long tick;
	short j;
	char was = underwater;
	underwater = (char)(health > 0 && posz > waterz(cursect));
	if (underwater)
	{
		tick++;
		if (!was) { tick = 1; snd("SPLASH"); }
		if (tick%60 == 20) snd("BUBBLES");
		if (tick%9 == 0)
		{
			j = spawn(cursect,posx+(sintable[(ang+512)&2047]>>7)+(krand()&63)-32,posy+(sintable[ang&2047]>>7)+(krand()&63)-32,posz+((krand()&127)<<4),BUBBLE,ST_EFFECT,(char)(8+(krand()&7)));
			(void)j;
		}
		if (devmode) { air = AIRMAX; return; }
		if (air > 0)
		{
			air--;
			if (tick%MOVESPERSECOND == 0) drown(1L);
			if (air == AIRMAX/4) setmessage("¡TE QUEDA POCO OXÍGENO!");
			if (air == 0) setmessage("¡SIN OXÍGENO! ¡SUBE!");
		}
		else if (tick%10 == 0) { drown(4L); painflash = 3; if (tick%40 == 0) snd("PHURT"); }
	}
	else
	{
		if (was && health > 0) snd(air < AIRMAX/3 ? "GASP" : "SPLASH");
		air = min(air+12,AIRMAX);
	}
}

// nadar: A sube, Z baja y, avanzando, se va hacia donde se mira; quieto, se sube flotando. Devuelve 0 si no se está nadando
static int swim(void)
{
	long wz, want, top, xvect, yvect, tz, ox, oy, k;

	if (leaping && hvel >= 0) leaping = 0;
	wz = waterz(cursect);
	if (!deepwater(cursect) || leaping || health <= 0 || posz+SWIMBODY < wz+(120<<4)) { swimming = 0; return 0; }
	if (!swimming)
	{
		swimming = 1;
		if (hvel > 300) { snd("SPLASH"); for(k=0;k<4;k++) spawn(cursect,posx+(krand()&127)-64,posy+(krand()&127)-64,wz-(8<<4),PUFF0,ST_EFFECT,24); }
		if (!wetmsg) { wetmsg = 1; setmessage("AGUA: A PARA SUBIR, Z PARA BUCEAR"); }
	}
	eyeh = max(eyeh-(40<<4),SWIMBODY);
	top = wz - FLOATEYE;
	if (jumpreq)
	{
		jumpreq = 0;
		if (posz <= top+(24<<4)) { leaping = 1; hvel = -JUMPVEL; posz += hvel; eyeh = SWIMBODY; swimming = 0; snd("SPLASH"); return 0; }     // de un salto, a la orilla
	}
	k = (runlock ^ (keystatus[K_LSHIFT]|keystatus[K_RSHIFT])) ? 3 : 2;
	xvect = ((fvel*k*(long)sintable[(ang+512)&2047])>>3) + ((svel*k*(long)sintable[ang&2047])>>3);
	yvect = ((fvel*k*(long)sintable[ang&2047])>>3) + ((svel*k*(long)sintable[(ang+1536)&2047])>>3);
	ox = posx; oy = posy;
	tz = posz + eyeh - STEPZ;
	if (xvect|yvect) clipmove(&posx,&posy,&tz,&cursect,xvect,yvect,PWALLDIST,PCEILDIST,(16<<4),CLIPMASK0);
	pushmove(&posx,&posy,&tz,&cursect,PWALLDIST,PCEILDIST,(16<<4),CLIPMASK0);
	getzrange(posx,posy,tz,cursect,&globhiz,&globhihit,&globloz,&globlohit,PWALLDIST,CLIPMASK0);
	if (avel) ang = (ang + ((avel*3)>>4)) & 2047;

	want = -100;                                             // la flotación
	if (fvel && (posz > top+(16<<4) || horiz < 85)) want -= (horiz-100)*fvel/32;
	if (keystatus[K_A]) want = -270;
	if (keystatus[K_Z]) want = 270;
	hvel += (want-hvel)/6;
	posz += hvel;
	if (!deepwater(cursect)) top = 0x80000000;               // ya se ha salido: manda el suelo
	if (posz < top) { posz = top; hvel = 0; }
	else if (hvel < 0 && posz < top+(20<<4) && !keystatus[K_A]) hvel /= 2;
	if (posz > globloz-eyeh) { posz = max(globloz-eyeh,posz-(48<<4)); hvel = 0; }
	if (posz < globhiz+(16<<4)) { posz = globhiz+(16<<4); if (hvel < 0) hvel = 0; }
	if (fvel|svel)
	{
		stepdist += labs(posx-ox)+labs(posy-oy);
		if (stepdist > 700) { stepdist = 0; sndv((krand()&1) ? "SWIM1" : "SWIM2",3900L+(krand()%400),underwater ? 90L : 170L); }
	}
	return 1;
}

static void moveplayer(void)
{
	long xvect, yvect, doubvel, goalz, tz, ox, oy;

	if (swim()) return;
	// agacharse: los ojos bajan; al soltar Z solo se levanta si cabe
	if (keystatus[K_Z] && health > 0) eyeh = max(eyeh-(40<<4),CROUCHEYE);
	else if (deepwater(cursect) && health > 0) eyeh = max(eyeh-(40<<4),SWIMBODY);      // en el aire, sobre el agua: las piernas, encogidas
	else if (eyeh < EYEHEIGHT && globloz-globhiz > EYEHEIGHT+(64<<4)) eyeh = min(eyeh+(40<<4),EYEHEIGHT);
	doubvel = (runlock ^ (keystatus[K_LSHIFT]|keystatus[K_RSHIFT])) ? 4 : 2;
	if (eyeh < EYEHEIGHT) doubvel = 1;
	xvect = yvect = 0;
	if (fvel)
	{
		xvect += ((fvel*doubvel*(long)sintable[(ang+512)&2047])>>3);
		yvect += ((fvel*doubvel*(long)sintable[ang&2047])>>3);
	}
	if (svel)
	{
		xvect += ((svel*doubvel*(long)sintable[ang&2047])>>3);
		yvect += ((svel*doubvel*(long)sintable[(ang+1536)&2047])>>3);
	}
	ox = posx; oy = posy;
	tz = posz + eyeh - STEPZ;
	if (xvect|yvect)
		clipmove(&posx,&posy,&tz,&cursect,xvect,yvect,PWALLDIST,PCEILDIST,(16<<4),CLIPMASK0);
	pushmove(&posx,&posy,&tz,&cursect,PWALLDIST,PCEILDIST,(16<<4),CLIPMASK0);
	getzrange(posx,posy,tz,cursect,&globhiz,&globhihit,&globloz,&globlohit,PWALLDIST,CLIPMASK0);

	if (avel) ang = (ang + ((avel*3)>>4)) & 2047;

	goalz = globloz - eyeh;
	if (health <= 0) goalz = globloz - (64<<4);
	if (goalz < globhiz + (48<<4)) goalz = globhiz + (48<<4);
	if (jumpreq)
	{
		jumpreq = 0;
		if (health > 0 && hvel == 0 && posz >= goalz-(8<<4)) { hvel = -JUMPVEL; posz -= 16; snd("JUMP"); }
	}
	if (posz < goalz)
	{
		hvel += 64;
		posz += hvel;
		if (posz > goalz) { if (hvel > 400 && health > 0) snd("LAND"); posz = goalz; hvel = 0; }
	}
	else { posz -= ((posz-goalz+1)>>1); hvel = 0; }
	if (posz < globhiz + (16<<4)) { posz = globhiz + (16<<4); if (hvel < 0) hvel = 0; }

	// los pasos: uno cada cierta distancia andada con los pies en el suelo
	if (health > 0 && hvel == 0 && (fvel|svel))
	{
		stepdist += labs(posx-ox) + labs(posy-oy);
		if (stepdist > 300+doubvel*60) { stepdist = 0; footstep(doubvel); }
	}
	else if (hvel) stepdist = 250;        // tras un salto o una caída, el primer paso llega enseguida
}

// --------------------------------------------------------------------- pantalla
static void drawnum(long x, long y, long n, char white)
{
	char buf[16];
	sprintf(buf,"%ld",n);
	drawtext(x,y,buf,white,0);
}

// la descarga del tesla: un rayo quebrado (halo azul y alma blanca) de los electrodos a la mira, con alguna rama
static void drawbolt(long x0, long y0, long x1, long y1)
{
	long k, n = 7, px, py, nx, ny, ox, oy, j;
	for(j=0;j<2;j++)
	{
		px = x0; py = y0;
		for(k=1;k<=n;k++)
		{
			nx = x0 + (x1-x0)*k/n; ny = y0 + (y1-y0)*k/n;
			if (k < n) { nx += (krand()%13)-6; ny += (krand()%9)-4; }
			for(ox=-1;ox<=1;ox++)
				for(oy=-1;oy<=1;oy++)
					if (ox|oy) drawline256((px+ox)<<12,(py+oy)<<12,(nx+ox)<<12,(ny+oy)<<12,152);
			drawline256(px<<12,py<<12,nx<<12,ny<<12,241);
			if ((krand()&3) == 0)
				drawline256(nx<<12,ny<<12,(nx+(krand()%25)-12)<<12,(ny+(krand()%17)-8)<<12,157);
			px = nx; py = ny;
		}
	}
}

static void drawhud(void)
{
	long i, bob, x, y, pic, shade, fireframe;
	char buf[32];

	// el arma: se balancea al andar, baja al recargar o al cambiarla
	bob = (fvel|svel) ? (sintable[(lockclock<<5)&2047]>>11) : 0;
	x = wvx[curweap] + bob;
	// el borde de abajo del arma, siempre pegado a la barra de estado (sin huecos debajo)
	y = VIEWY2 + 1 - tilesizy[WV_XBOW + (curweap-1)*2] + 6 + wdrop[curweap] + (klabs(bob)>>1);
	if (reloadtime > 0) y += max(min(reloadtime,wreload[curweap]-reloadtime),0)*3;     // (tras vaciarla, antes de bajar espera lo que dura el disparo)
	if (raise > 0) y += raise*6;
	if (health <= 0) y += 80;
	fireframe = firetime > 0 && firetime > wrate[curweap]-(curweap == W_MG ? 2 : 5);
	if (curweap == W_XBOW && magv[W_XBOW] == 0) fireframe = 1;     // la ballesta sin flecha
	if (curweap == W_TNT && firetime > 0) y += 60;                   // la mano vuelve tras lanzar
	if (curweap == W_TNT && ammov[A_TNT] == 0) y += 200;
	if (curweap == W_BAZOOKA && magv[W_BAZOOKA] == 0 && reloadtime <= 0) fireframe = 1;
	if (curweap == W_TESLA) fireframe = teslabolt > 0;
	if (curweap == W_KNIFE) fireframe = firetime > wrate[W_KNIFE]-6;
	pic = WV_XBOW + (curweap-1)*2 + (fireframe ? 1 : 0);
	if (fireframe && curweap != W_XBOW && curweap != W_TNT && curweap != W_BAZOOKA && curweap != W_KNIFE) y += 3;   // retroceso
	shade = sector[cursect].floorshade>>1;
	if (fireframe && curweap != W_XBOW && curweap != W_KNIFE) shade = -8;
	rotatesprite(x<<16,y<<16,65536L,0,pic,shade,0,2+16,0L,0L,xdim-1L,VIEWY2);
	if (curweap == W_TESLA && teslabolt > 0 && health > 0) drawbolt(x+TESLAMX-WVX8,y+TESLAMY-WVY8-HUDDY,160,AIMROW);

	// el oxígeno: una barra azul que se vuelve roja, mientras no esté llena
	if (air < AIRMAX && health > 0)
	{
		long w = 100*air/AIRMAX;
		drawtext(160,132,"OXÍGENO",(char)(air < AIRMAX/4 && (lockclock&32) ? 0 : 1),1);
		for(i=0;i<5;i++)
		{
			drawline256(109L<<12,(142+i)<<12,212L<<12,(142+i)<<12,240);
			if (w > 0) drawline256(110L<<12,(142+i)<<12,(110+w)<<12,(142+i)<<12,air < AIRMAX/4 ? 90 : i == 0 ? 157 : 152);
		}
	}

	if (painflash > 0)
		rotatesprite(160<<16,84<<16,40L<<16,0,REDFLASH,0,0,1+2,0L,0L,xdim-1L,VIEWY2);
	if (health > 0)
		rotatesprite(160<<16,AIMY<<16,65536L,0,CROSSHAIR,0,0,2,0L,0L,xdim-1L,VIEWY2);

	// la vida del jefe, abajo en la vista, en cuanto despierta
	if (boss >= 0 && bossawake && !bossdead)
	{
		long w = 180*max(sprhp[boss],0)/ehp[T_LORD];
		drawtext(160,143,"EL SEÑOR DE LA FORTALEZA",0,1);
		for(i=0;i<5;i++)
		{
			drawline256(69L<<12,(153+i)<<12,252L<<12,(153+i)<<12,240);
			if (w > 0) drawline256(70L<<12,(153+i)<<12,(70+w)<<12,(153+i)<<12,i == 0 ? 93 : 90);
		}
	}

	// barra de estado
	rotatesprite(0,168L<<16,65536L,0,STATUSBAR,0,0,2+8+16+64,0L,0L,xdim-1L,ydim-1L);
	drawnum(30,180,health,1);
	sprintf(buf,"x%ld",lives); drawtext(52,180,buf,0,0);
	for(i=0;i<4;i++)
		rotatesprite((82+i*19)<<16,174L<<16,49152L,0,i<pieces?PIECE:PIECE_OFF,0,0,2+8+16,0L,0L,xdim-1L,ydim-1L);
	if (curweap == W_KNIFE) strcpy(buf,"--");
	else if (wmagsize[curweap] > 0) sprintf(buf,"%ld/%ld",magv[curweap],ammov[wammo[curweap]]);
	else sprintf(buf,"%ld",ammov[wammo[curweap]]);
	drawtext(198,180,buf,1,0);
	sprintf(buf,"%ld",weapslot[curweap]); drawtext(226,172,buf,0,0);
	sprintf(buf,"%06ld",score); drawtext(279,180,buf,0,1);

	// escudo y doblador, arriba a la izquierda
	y = 4;
	if (armor > 0)
	{
		rotatesprite(4<<16,y<<16,24000L,0,SHIELD,0,0,2+16,0L,0L,xdim-1L,VIEWY2);
		sprintf(buf,"%ld",armor); drawtext(22,y+4,buf,1,0); y += 20;
	}
	if (doubletime > 0)
	{
		rotatesprite(4<<16,y<<16,32768L,0,DOUBLER,0,0,2+16,0L,0L,xdim-1L,VIEWY2);
		sprintf(buf,"X2 %ld",doubletime/MOVESPERSECOND); drawtext(22,y+4,buf,(doubletime/10)&1,0);
	}

	// tiempo y mensajes
	i = levelclock/MOVESPERSECOND;
	sprintf(buf,"%ld:%02ld",i/60,i%60); drawtext(316-textwidth(buf),4,buf,0,0);
	if (devmode) drawtext(316-textwidth("DESARROLLADOR"),16,"DESARROLLADOR",0,0);
	if (totalclock < messagetime) drawtext(160,20,message,1,1);
}

static void drawview(void)
{
	setears(posx,posy,(long)sintable[(ang+512)&2047]<<14,(long)sintable[ang&2047]<<14);
	if (underwater)                       // bajo el agua: turbio, azulado y con vaivén
	{
		visibility = 1500;
		drawrooms(posx,posy,posz,(short)((ang+(sintable[(totalclock*3)&2047]>>11))&2047),horiz+(sintable[(totalclock*4+600)&2047]>>12),cursect);
		drawmasks();
		rotatesprite(160<<16,84<<16,40L<<16,0,WATERTINT,0,0,1+2,0L,0L,xdim-1L,VIEWY2);
		visibility = 512;
		drawhud();
		return;
	}
	drawrooms(posx,posy,posz,ang,horiz,cursect);
	drawmasks();
	drawhud();
}

static void drawtitlebg(char dark)
{
	rotatesprite(0,0,65536L,0,TITLE,dark?16:0,0,2+8+16+64,0L,0L,xdim-1L,ydim-1L);
}

static void waitrelease(void)
{
	long t;
	t = totalclock + TIMERINTSPERSECOND/3;
	while (totalclock < t) pumpsong();
	flushkeys();
}

// --------------------------------------------------------------------- partida
#define NUMLEVELS 8
static char *levelfile[NUMLEVELS] = { "mazmorra.map", "patio.map", "torre.map", "muralla.map", "catacumb.map", "cementer.map", "minas.map", "senor.map" };
static char *levelnames[NUMLEVELS] = { "NIVEL 1: LAS MAZMORRAS", "NIVEL 2: EL PATIO DE ARMAS", "NIVEL 3: LA TORRE DEL HOMENAJE", "NIVEL 4: LAS MURALLAS",
	"NIVEL 5: LAS CATACUMBAS", "NIVEL 6: EL CEMENTERIO", "NIVEL 7: LAS MINAS DE HIERRO", "NIVEL 8: EL SALÓN DEL SEÑOR" };
static char *levelexit[NUMLEVELS] = { "¡HAS SALIDO DE LAS MAZMORRAS!", "¡HAS CRUZADO EL PATIO DE ARMAS!", "¡HAS SUBIDO A LO ALTO DE LA TORRE!", "¡HAS CRUZADO LAS MURALLAS!",
	"¡HAS SALIDO DE LAS CATACUMBAS!", "¡HAS DEJADO ATRÁS EL CEMENTERIO!", "¡HAS ATRAVESADO LAS MINAS!", "¡HAS VENCIDO AL SEÑOR DE LA FORTALEZA!" };
static char outdoors[NUMLEVELS] = { 0, 1, 0, 1, 0, 1, 0, 0 };
static long level;               // 0..NUMLEVELS-1
static long firstlevel;          // FORT -NIVEL n: empieza en el nivel n (para probar)
static char *levelname;
static char *mapfile;            // FORT fichero.map: juega solo ese mapa
static char allweapons;          // FORT -ARMAS: empieza con todas las armas (para probar)

static void loadrecord(void)
{
	int fil;
	record = 0;
	if ((fil = open("fort.rec",O_BINARY|O_RDONLY)) != -1) { read(fil,&record,4); close(fil); }
}

static void saverecord(void)
{
	int fil;
	if ((fil = open("fort.rec",O_BINARY|O_WRONLY|O_CREAT|O_TRUNC,S_IREAD|S_IWRITE)) != -1) { write(fil,&record,4); close(fil); }
}

// ------------------------------------------------------------ los volúmenes (FORT.CFG)
static void loadconfig(void)
{
	int fil;
	unsigned char b[4];
	if ((fil = open("fort.cfg",O_BINARY|O_RDONLY)) == -1) return;
	if (read(fil,b,4) == 4 && b[0] == 'F' && b[1] == 'C' && b[2] <= MAXVOL && b[3] <= MAXVOL) { sfxvol = b[2]; musvol = b[3]; }
	close(fil);
}

static void saveconfig(void)
{
	int fil;
	unsigned char b[4];
	b[0] = 'F'; b[1] = 'C'; b[2] = (unsigned char)sfxvol; b[3] = (unsigned char)musvol;
	if ((fil = open("fort.cfg",O_BINARY|O_WRONLY|O_CREAT|O_TRUNC,S_IREAD|S_IWRITE)) != -1) { write(fil,b,4); close(fil); }
}

static long windvol(void) { return (outdoorlevel ? 80L : 45L)*musvol/MAXVOL; }     // el viento de fondo cuenta como música

// lo que suena de fondo en un nivel: el viento (más flojo bajo techo) y, solo el primer minuto, el órgano.
// ORGANO.RAW dura 60 s justos; al cargar una partida sigue por donde iba el reloj del nivel.
static void levelsound(void)
{
	stopsound("WIND");
	sndloop("WIND",4096L,windvol());
	if (levelclock < 60L*MOVESPERSECOND) playsong("organo.raw",170L,levelclock*(22222L/MOVESPERSECOND));
	else stopsong();
}

static int startlevel(void)
{
	short i;
	long z;

	levelname = mapfile ? mapfile : levelnames[level];
	if (loadboard(mapfile ? mapfile : levelfile[level],&posx,&posy,&z,&ang,&cursect) < 0) return -1;
	posz = z - EYEHEIGHT; eyeh = EYEHEIGHT;
	startx = posx; starty = posy; startz = posz; startang = ang; startsect = cursect;
	horiz = 100; hvel = 0; fvel = svel = avel = 0;
	pieces = 0; kills = 0; numenemies = 0; secrets = 0; numsecrets = 0; levelclock = 0; animcnt = 0; nextscare = 0;
	firetime = reloadtime = painflash = deadtime = doubletime = raise = 0;
	memset(doortime,0,sizeof(doortime));
	for(i=0;i<numsectors;i++) if (sector[i].lotag == 5) numsecrets++;
	boss = -1; bossawake = bossdead = 0;
	for(i=headspritestat[ST_ENEMY];i>=0;i=nextspritestat[i])
	{
		numenemies++;
		sprtype[i] = (char)(sprite[i].lotag >= 0 && sprite[i].lotag < NUMETYPES ? sprite[i].lotag : 0);
		if (sprtype[i] == T_LORD) boss = i;
		sprhp[i] = ehp[sprtype[i]]; sprburst[i] = 0; sprstate[i] = E_WANDER; sprtimer[i] = 40 + (krand()&63); sprcool[i] = krand()&63;
	}
	setmessage(levelname);
	outdoorlevel = (char)(!mapfile && outdoors[level]);
	levelsound();
	stepdist = 0;
	air = AIRMAX; swimming = underwater = leaping = wetmsg = 0;
	return 0;
}

static void respawn(void)
{
	air = AIRMAX; swimming = underwater = leaping = 0;
	posx = startx; posy = starty; posz = startz; ang = startang; cursect = startsect;
	eyeh = EYEHEIGHT;
	horiz = 100; hvel = 0; health = 100; deadtime = 0; reloadtime = firetime = 0; raise = 12;
	setmessage("VUELVES A EMPEZAR");
}

// el modo desarrollador: todas las armas cargadas, la munición al máximo y la vida y el escudo a tope
static void devgive(void)
{
	long i;
	for(i=1;i<=NUMWEAPONS;i++) { have[i] = 1; if (wmagsize[i] > magv[i]) magv[i] = wmagsize[i]; }
	for(i=0;i<NUMAMMO;i++) ammov[i] = ammomax[i];
	if (health > 0) health = 100;
	armor = 100;
}

// ------------------------------------------------------------ partidas guardadas (FORT1.SAV .. FORT5.SAV)
#define NUMSLOTS 5
#define SAVEMAGIC 0x31565346L            // "FSV1"
typedef struct { long magic; long level; char desc[48]; } savehead;

static void slotfile(long n, char *buf) { sprintf(buf,"fort%ld.sav",n+1); }

static int readhead(long n, savehead *h)
{
	int fil;
	char nm[16];
	slotfile(n,nm);
	if ((fil = open(nm,O_BINARY|O_RDONLY)) == -1) return -1;
	if (read(fil,h,sizeof(savehead)) != sizeof(savehead) || h->magic != SAVEMAGIC || h->level < 0 || h->level >= NUMLEVELS) { close(fil); return -1; }
	close(fil);
	return 0;
}

static long sio(int fil, void *p, long n, char wr) { return wr ? (write(fil,p,n) == n) : (read(fil,p,n) == n); }

// todo el estado de la partida: el mapa entero tal como está (puertas, cofres, enemigos, proyectiles) y el jugador
static long gamestate(int fil, char wr)
{
	long i, ok = 1, ofs[MAXANIM];
#define IO(p,n) ok &= sio(fil,(void *)(p),(long)(n),wr)
#define V(x) IO(&(x),sizeof(x))
	V(numsectors); V(numwalls);
	if (numsectors < 0 || numsectors > MAXSECTORS || numwalls < 0 || numwalls > MAXWALLS) return 0;
	IO(sector,numsectors*sizeof(sectortype)); IO(wall,numwalls*sizeof(walltype));
	IO(sprite,sizeof(sprite));
	IO(headspritesect,sizeof(headspritesect)); IO(prevspritesect,sizeof(prevspritesect)); IO(nextspritesect,sizeof(nextspritesect));
	IO(headspritestat,sizeof(headspritestat)); IO(prevspritestat,sizeof(prevspritestat)); IO(nextspritestat,sizeof(nextspritestat));
	IO(sprhp,sizeof(sprhp)); IO(sprtimer,sizeof(sprtimer)); IO(sprstate,sizeof(sprstate)); IO(sprcool,sizeof(sprcool));
	IO(sprtype,sizeof(sprtype)); IO(sprburst,sizeof(sprburst));
	V(posx); V(posy); V(posz); V(horiz); V(hvel); V(eyeh); V(ang); V(cursect);
	V(startx); V(starty); V(startz); V(startang); V(startsect);
	V(health); V(armor); V(lives); V(score); V(pieces); V(nextlife);
	V(kills); V(numenemies); V(secrets); V(numsecrets); V(levelclock);
	V(firetime); V(reloadtime); V(painflash); V(deadtime); V(doubletime); V(raise);
	IO(have,sizeof(have)); IO(magv,sizeof(magv)); IO(ammov,sizeof(ammov)); V(curweap); V(wantweap);
	V(boss); V(bossawake); V(bossdead); V(nextscare);
	if (wr) for(i=0;i<animcnt;i++) ofs[i] = (char *)animptr[i] - (char *)sector;
	V(animcnt);
	if (animcnt < 0 || animcnt > MAXANIM) return 0;
	IO(ofs,sizeof(ofs)); IO(animgoal,sizeof(animgoal)); IO(animvel,sizeof(animvel));
	if (!wr) for(i=0;i<animcnt;i++) animptr[i] = (long *)((char *)sector + ofs[i]);
	IO(doortime,sizeof(doortime));
#undef V
#undef IO
	return ok;
}

static int savegame(long n)
{
	int fil;
	long ok, t = levelclock/MOVESPERSECOND;
	char nm[16];
	savehead h;
	memset(&h,0,sizeof(h));
	h.magic = SAVEMAGIC; h.level = level;
	sprintf(h.desc,"%.38s  %ld:%02ld",levelnames[level],t/60,t%60);
	slotfile(n,nm);
	if ((fil = open(nm,O_BINARY|O_WRONLY|O_CREAT|O_TRUNC,S_IREAD|S_IWRITE)) == -1) return -1;
	ok = (write(fil,&h,sizeof(h)) == sizeof(h)) && gamestate(fil,1);
	close(fil);
	if (!ok) { remove(nm); return -1; }
	return 0;
}

static int loadgame(long n)
{
	int fil;
	long ok;
	char nm[16];
	savehead h;
	if (readhead(n,&h) < 0) return -1;
	slotfile(n,nm);
	if ((fil = open(nm,O_BINARY|O_RDONLY)) == -1) return -1;
	read(fil,&h,sizeof(h));
	ok = gamestate(fil,0);
	close(fil);
	if (!ok) return -2;                   // el mapa se ha quedado a medias: no se puede seguir
	level = h.level;
	levelname = levelnames[level];
	fvel = svel = avel = 0; stepdist = 0;
	air = AIRMAX; swimming = underwater = leaping = 0;
	if (teslaon) { stopsound("TESLA"); teslaon = 0; }
	outdoorlevel = outdoors[level];
	levelsound();
	return 0;
}

// ------------------------------------------------------------ el menú: dentro de la capucha del monje (tools/forge/MenuArt.cs)
static char bigchars[] = "ABCDEFGHIJKLMNÑOPQRSTUVWXYZÁÉÍÓÚ:";

static void menupic(long x, long y, short pic, long shade)
{
	rotatesprite(x<<16,y<<16,65536L,0,pic,(signed char)shade,0,2+8+16,0L,0L,xdim-1L,ydim-1L);
}

static void bigtext(long y, char *s, char lit, long shade)     // centrado; y: borde de arriba de las letras, sin contar el acento
{
	long i, x, w, c;
	char *p;
	for(i=w=0;s[i];i++) w += (p = strchr(bigchars,s[i])) ? tilesizx[BIGFONT+(p-bigchars)]-1 : 6;
	for(i=0,x=160-(w>>1);s[i];i++)
		if ((p = strchr(bigchars,s[i])) != 0)
		{
			c = p-bigchars;
			menupic(x,y-5,(short)((lit ? BIGFONTL : BIGFONT)+c),shade);
			x += tilesizx[BIGFONT+c]-1;
		}
		else x += 6;
}

// la partida en penumbra, la capucha alrededor y los ojos, que se inclinan hacia la opción elegida (sel de 0 a 5)
static void menuback(char ingame, char *title, long sel)
{
	long i, n, m, x, t = totalclock, y2 = ingame ? (long)VIEWY2 : ydim-1L;
	if (ingame)
	{
		drawview();
		for(i=0;i<2;i++) rotatesprite(0L,0L,40L<<16,0,MENUDARK,0,0,1+2+8+16,0L,0L,xdim-1L,y2);
	}
	else drawtitlebg(1);
	rotatesprite(0L,0L,65536L,0,MENUHOOD,0,0,2+8+16,0L,0L,xdim-1L,y2);
	for(i=0;i<6;i++)                      // pavesas que suben despacio y se apagan
	{
		n = t+i*611; m = 1500+i*170;
		x = 80+((n/m)*89+i*53)%160+(sintable[(n*2)&2047]>>12);
		n %= m;
		menupic(x,160-n*140/m,MENUSPARK,n*26/m);
	}
	if (t%1500 > 36)                      // parpadea cada cinco segundos
	{
		i = 3+(sintable[(t*3)&2047]>>13); // el ascua respira
		menupic(125,12+sel,MENUEYEL,i);
		menupic(170,12+sel,MENUEYER,i);
	}
	bigtext(34,title,0,3);
}

// la lista de las 5 ranuras; devuelve la elegida o -1. En la de cargar no se puede elegir una vacía.
static long slotmenu(char saving, char ingame)
{
	static long sel;
	long i, k;
	char buf[64];
	savehead h;
	char used[NUMSLOTS];
	for(i=0;i<NUMSLOTS;i++) used[i] = (char)(readhead(i,&h) == 0);
	flushkeys();
	while (1)
	{
		menuback(ingame,saving ? "GUARDAR PARTIDA" : "CARGAR PARTIDA",sel);
		for(i=0;i<NUMSLOTS;i++)
		{
			if (used[i] && readhead(i,&h) == 0) sprintf(buf,"%ld. %s",i+1,h.desc);
			else sprintf(buf,"%ld. - VACÍA -",i+1);
			if (i == sel) { char b2[72]; sprintf(b2,"> %s <",buf); drawtext(160,62+i*16,b2,1,1); }
			else drawtext(160,62+i*16,buf,0,1);
		}
		drawtext(160,148,"FLECHAS Y ENTER - ESC PARA VOLVER",0,1);
		flip();
		k = readkey();
		if (k == K_UP || k == K_KUP) sel = (sel+NUMSLOTS-1)%NUMSLOTS;
		else if (k == K_DOWN || k == K_KDOWN) sel = (sel+1)%NUMSLOTS;
		else if (k >= 2 && k <= 1+NUMSLOTS) sel = k-2;             // también con las teclas 1..5
		else if (k == K_ESC) { waitrelease(); return -1; }
		else if (k == K_ENTER || k == K_KPENTER || k == K_SPACE)
		{
			if (!saving && !used[sel]) { snd("LOCKED"); continue; }
			waitrelease();
			return sel;
		}
	}
}

// el volumen de los efectos y el de la música, en velas; se oye al momento
static void volumemenu(void)
{
	static char *names[3] = { "EFECTOS", "MÚSICA", "VOLVER" };
	long sel = 0, i, j, k, d, flick;
	long *v;
	char preview = 0;
	flushkeys();
	while (1)
	{
		flick = sintable[(totalclock*5)&2047]>>13;
		menuback(1,"VOLUMEN",sel*2);
		for(i=0;i<3;i++)
		{
			bigtext(56+i*40,names[i],i == sel,i == sel ? 1+flick : 8);
			if (i == 2) break;
			v = i ? &musvol : &sfxvol;
			for(j=0;j<MAXVOL;j++)
				menupic(100+j*12,69+i*40,j < *v ? MENUCANDLEL : MENUCANDLE,i != sel ? 9 : j < *v ? ((totalclock/9+j*5)%7 == 0 ? 3 : 0) : 0);
		}
		if (sel < 2) drawtext(160,156,"IZQUIERDA Y DERECHA",0,1);
		flip();
		k = readkey();
		if (k == K_UP || k == K_KUP) sel = (sel+2)%3;
		else if (k == K_DOWN || k == K_KDOWN) sel = (sel+1)%3;
		else if (k == K_ESC || (sel == 2 && (k == K_ENTER || k == K_KPENTER || k == K_SPACE))) break;
		else if (sel < 2 && (k == K_LEFT || k == K_KLEFT || k == K_RIGHT || k == K_KRIGHT))
		{
			d = (k == K_LEFT || k == K_KLEFT) ? -1 : 1;
			v = sel ? &musvol : &sfxvol;
			*v = min(max(*v+d,0L),(long)MAXVOL);
			if (sel == 0) { snd("XBOW"); continue; }
			loopvol("WIND",windvol());
			if (songfil >= 0) loopvol("STREAM",songvol*musvol/MAXVOL);
			else { playsong("organo.raw",170L,0L); preview = 1; }      // pasado el primer minuto no suena nada: una muestra
		}
	}
	if (preview) stopsong();
	saveconfig();
	waitrelease();
	flushkeys();
}

// el menú de ESC: continuar, guardar, cargar, volumen, modo desarrollador (sí/no) y abandonar. Devuelve -1 si se abandona.
static int pausemenu(void)
{
	static char *opts[6] = { "CONTINUAR", "GUARDAR PARTIDA", "CARGAR PARTIDA", "VOLUMEN", 0, "ABANDONAR" };
	long sel = 0, i, k, n;
	char buf[64];
	if (teslaon) { stopsound("TESLA"); teslaon = 0; }
	flushkeys();
	while (1)
	{
		menuback(1,"PAUSA",sel);
		for(i=0;i<6;i++)
		{
			if (opts[i]) strcpy(buf,opts[i]);
			else sprintf(buf,"DESARROLLADOR: %s",devmode ? "SÍ" : "NO");
			bigtext(56+i*16,buf,i == sel,i == sel ? 1+(sintable[(totalclock*5)&2047]>>13) : 8);     // la elegida arde
		}
		if (sel == 4) drawtext(160,157,"TODAS LAS ARMAS E INVENCIBLE",0,1);
		flip();
		k = readkey();
		if (k == K_UP || k == K_KUP) sel = (sel+5)%6;
		else if (k == K_DOWN || k == K_KDOWN) sel = (sel+1)%6;
		else if (k == K_ESC) break;
		else if (k == K_ENTER || k == K_KPENTER || k == K_SPACE)
		{
			if (sel == 0) break;
			if (sel == 5) return -1;
			if (sel == 3) { volumemenu(); continue; }
			if (sel == 1)
			{
				if (health <= 0) { snd("LOCKED"); setmessage("NO SE PUEDE GUARDAR ESTANDO MUERTO"); break; }
				if ((n = slotmenu(1,1)) < 0) { flushkeys(); continue; }
				if (savegame(n) < 0) { snd("LOCKED"); setmessage("NO SE HA PODIDO GUARDAR LA PARTIDA"); }
				else { snd("PICKUP"); sprintf(buf,"PARTIDA GUARDADA EN LA RANURA %ld",n+1); setmessage(buf); }
				break;
			}
			if (sel == 2)
			{
				if ((n = slotmenu(0,1)) < 0) { flushkeys(); continue; }
				k = loadgame(n);
				if (k == -2) return -1;     // fichero roto a medias: se vuelve al título
				if (k < 0) { snd("LOCKED"); setmessage("NO SE HA PODIDO CARGAR LA PARTIDA"); }
				else { sprintf(buf,"PARTIDA CARGADA: %s",levelname); setmessage(buf); }
				break;
			}
			devmode ^= 1;
			if (devmode) { devgive(); snd("POWERUP"); setmessage("MODO DESARROLLADOR: TODAS LAS ARMAS E INVENCIBLE"); }
			else { snd("WEAPON"); setmessage("MODO DESARROLLADOR DESACTIVADO"); }
		}
	}
	waitrelease();
	return 0;
}

// devuelve 1 si se completa el nivel, 0 si se acaban las vidas, -1 si se abandona
static int playlevel(void)
{
	long k;

	lockclock = totalclock;
	while (1)
	{
		while (totalclock >= lockclock + TICSPERMOVE)
		{
			lockclock += TICSPERMOVE;
			levelclock++;
			if (health > 0)
			{
				playerinput();
				teslashot = 0;
				if (keystatus[K_LCTRL]|keystatus[K_RCTRL]) fire();
				if (keystatus[K_R]) startreload();
			}
			else { fvel = svel = avel = 0; teslashot = 0; }
			if (teslaon && !teslashot) { stopsound("TESLA"); teslaon = 0; }
			if (teslabolt > 0 && !teslashot) teslabolt--;
			moveplayer();
			breathe();
			doanims(); doors(); doenemies(); doprojectiles(); doeffects(); pickups(); doreload();
			if (health > 0) checksecret();
			if (devmode) for(k=0;k<NUMAMMO;k++) ammov[k] = ammomax[k];
			if (firetime > 0) firetime--;
			if (raise > 0) raise--;
			if (painflash > 0) painflash--;
			if (doubletime > 0 && --doubletime == 0) setmessage("SE ACABÓ EL DOBLADOR");
			if (health <= 0 && ++deadtime > MOVESPERSECOND*2)
			{
				lives--;
				if (lives <= 0) return 0;
				respawn();
			}
			if (health > 0 && sector[cursect].lotag == 3) return 1;
		}
		while ((k = readkey()) != 0)
		{
			if (k == K_SPACE || k == K_E || k == K_ENTER || k == K_KPENTER) { if (health > 0) use(); }
			if (k == K_A) jumpreq = 1;
			if (k == K_CAPS) { runlock ^= 1; setmessage(runlock ? "CORRER: SIEMPRE" : "CORRER: CON MAYÚSCULAS"); }
			if (k >= 2 && k <= 10) selectweapon(slotweap[k-1]);   // teclas 1 a 9
			if (k == K_ESC)
			{
				if (pausemenu() < 0) return -1;
				lockclock = totalclock;
			}
		}
		drawview();
		flip();
	}
}

static void levelcomplete(void)
{
	long secs, bonus, allbonus, y;
	char buf[64];

	secs = levelclock/MOVESPERSECOND;
	bonus = (480-secs)*5; if (bonus < 0) bonus = 0;
	allbonus = (kills >= numenemies) ? 500 : 0;
	addscore(bonus+allbonus);
	if (lives < 7) lives++;

	flushkeys();
	while (1)
	{
		drawtitlebg(1);
		y = 36;
		drawtext(160,y,mapfile ? "¡MAPA SUPERADO!" : levelexit[level],1,1); y += 24;
		sprintf(buf,"TIEMPO: %ld:%02ld   BONO: %ld",secs/60,secs%60,bonus); drawtext(160,y,buf,0,1); y += 14;
		sprintf(buf,"ENEMIGOS: %ld DE %ld   BONO: %ld",kills,numenemies,allbonus); drawtext(160,y,buf,0,1); y += 14;
		sprintf(buf,"ZONAS SECRETAS: %ld DE %ld",secrets,numsecrets); drawtext(160,y,buf,0,1); y += 14;
		drawtext(160,y,"+1 VIDA",0,1); y += 14;
		sprintf(buf,"PUNTOS: %ld",score); drawtext(160,y,buf,1,1); y += 28;
		if (mapfile == 0 && level == NUMLEVELS-1) drawtext(160,y,"¡LA FORTALEZA ES TUYA! ¡ERES LIBRE!",1,1);
		else if (mapfile == 0) { sprintf(buf,"SIGUIENTE: %s",levelnames[level+1]); drawtext(160,y,buf,0,1); }
		y += 12;
		drawtext(160,y,"PULSA ENTER",1,1);
		flip();
		y = readkey();                    // también una pulsación corta, entre imagen e imagen
		if (y == K_ENTER || y == K_KPENTER || y == K_ESC || (keystatus[K_ENTER]|keystatus[K_KPENTER]|keystatus[K_ESC])) break;
	}
	waitrelease();
}

static void gameover(void)
{
	char buf[64];
	long t;
	t = totalclock + TIMERINTSPERSECOND*5;
	flushkeys();
	while (totalclock < t)
	{
		drawtitlebg(1);
		drawtext(160,70,"FIN DE LA PARTIDA",1,1);
		sprintf(buf,"PUNTOS: %ld",score); drawtext(160,96,buf,0,1);
		if (score >= record && score > 0) drawtext(160,112,"¡NUEVO RÉCORD!",1,1);
		flip();
		if (readkey() == K_ENTER) break;
	}
	waitrelease();
}

// --------------------------------------------------------------------- el final
// Noche de luna llena: el protagonista sube a una barca en el muelle y se aleja remando mientras salen los
// créditos. Las capas las dibuja tools/forge/Ending.cs. Dura lo que la canción (MEMORIA.RAW, 180 s).
#define ENDHORIZON 112
#define ENDMOONX 232                   // la barca va hacia el reflejo de la luna
#define ENDBOATX 150
#define SECS(n) ((long)(n)*TIMERINTSPERSECOND)
#define ENDLENGTH SECS(179)

#define CREDITSTART SECS(12)           // el texto empieza a subir cuando zarpa la barca
#define CREDITSPEED 22                 // píxeles por segundo
#define CREDITX 110
typedef struct { long y; char big; char *text; } creditline;     // y: dentro del rollo
static creditline credits[] =
{
	{   0, 1, "THE FORTRESS" },
	{  20, 0, "LA FUGA DEL CASTILLO" },
	{  70, 0, "PROGRAMMER" },
	{  82, 1, "JON URRUTIA" },
	{ 126, 0, "ARCHITECT" },
	{ 138, 1, "JAVI URRUTIA" },
	{ 182, 0, "BUILD ENGINE" },
	{ 194, 1, "KEN SILVERMAN" },
	{ 214, 0, "(C) 1993-1997" },
	{ 300, 1, "FIN" },                   // el último se queda arriba hasta que acaba la canción
};
#define NUMCREDITS ((long)(sizeof(credits)/sizeof(credits[0])))

static void drawpic(long x, long y, long z, short pic, long shade, char stat)    // x, y en 16.16
{
	rotatesprite(x,y,z,0,pic,(signed char)shade,0,(char)(2+8+16+stat),0L,0L,xdim-1L,ydim-1L);
}

static void drawfadetext(long x, long y, char *s, char big, long shade)   // centrado en x
{
	long i, c, z = big ? 131072L : 65536L, w = big ? 12 : 6;
	x -= (strlen(s)*w)>>1;
	for(i=0;s[i];i++,x+=w)
	{
		c = fontmap[(unsigned char)s[i]];
		if (c <= 0) continue;
		drawpic((x+1)<<16,(y+1)<<16,z,(short)(FONTW+c),31,0);           // sombra
		drawpic(x<<16,y<<16,z,(short)((big?FONTW:FONT)+c),shade,0);
	}
}

static void drawclouds(short pic, long y, long x, long shade)      // x: desplazamiento en 16.16
{
	x = -(x&((512L<<16)-1));
	drawpic(x,y<<16,65536L,pic,shade,1);
	drawpic(x+(512L<<16),y<<16,65536L,pic,shade,1);
}

static void ending(void)
{
	long t0, t, i, s, d, x, y, z, shade, row;
	short pic;

	if (teslaon) { stopsound("TESLA"); teslaon = 0; }
	playsong("memoria.raw",255L,0L);
	flushkeys();
	t0 = totalclock;
	while ((t = totalclock-t0) < ENDLENGTH)
	{
		shade = 0;                                                    // entra y sale en negro
		if (t < SECS(3)) shade = 31-t*31/SECS(3);
		if (t > ENDLENGTH-SECS(6)) shade = (t-ENDLENGTH+SECS(6))*32/SECS(6);
		if (shade > 31) shade = 31;

		drawpic(0L,0L,65536L,END_SKY,shade,64);
		drawclouds(END_CLOUDB,34L,t*470,shade);                       // las bajas, más despacio
		drawclouds(END_CLOUDA,2L,t*1000+(170L<<16),shade);
		drawpic(0L,(long)ENDHORIZON<<16,65536L,(short)(END_SEA+(t/28)%24),shade,64);
		drawpic(0L,40L<<16,65536L,END_LAND,shade,0);
		drawpic(0L,148L<<16,65536L,END_PIER,shade,0);

		// la barca: d es la distancia (1 = junto al muelle) y todo mengua hacia el punto de fuga, bajo la luna
		s = 0;
		if (t > SECS(12)) s = divscale16(min(t-SECS(12),SECS(145)),SECS(145));
		d = 65536L+mulscale16(9L<<16,(s>>2)+((mulscale16(s,s)*3)>>2));
		row = (t/90)&7;                                               // una palada cada 2,6 segundos
		if (t < SECS(10)+SECS(1)/2) { pic = END_BOAT; z = 65536L; i = 0; }
		else if (d < 2*65536L) { pic = (short)(END_ROWL0+row); z = divscale16(65536L,d); i = 0; }
		else if (d < 4*65536L) { pic = (short)(END_ROWM0+row); z = divscale16(2*65536L,d); i = 1; }
		else { pic = (short)(END_ROWS0+row); z = divscale16(4*65536L,d); i = 2; }
		x = ((long)ENDMOONX<<16)+divscale16((long)(ENDBOATX-ENDMOONX)<<16,d);
		y = ((long)ENDHORIZON<<16)+divscale16(56L<<16,d);
		y += divscale16((long)sintable[(t*3)&2047]<<2,d);             // el vaivén de las olas
		drawpic(x-(56L>>i)*z,y-(44L>>i)*z,z,pic,shade,0);

		// el protagonista: anda por el muelle y salta a la barca
		if (t < SECS(10)+SECS(1)/2)
		{
			if (t < SECS(10)) { x = -20+t*142/SECS(10); y = 158; pic = (short)(END_WALK0+(t/32)%6); }
			else
			{
				i = (t-SECS(10))*256/(SECS(1)/2);                     // 0..255
				x = 122+(i*28>>8); y = 158+(i*8>>8)-((i*(256-i))>>11); pic = END_WALK0+1;
			}
			drawpic((x-15)<<16,(y-42)<<16,65536L,pic,shade,0);
		}

		if (t >= CREDITSTART)                                         // los créditos: suben de abajo a arriba
			for(i=0;i<NUMCREDITS;i++)
			{
				y = 200+credits[i].y-(t-CREDITSTART)*CREDITSPEED/TIMERINTSPERSECOND;
				if (i == NUMCREDITS-1 && y < 18) y = 18;
				if (y > -20 && y < 200) drawfadetext(CREDITX,y,credits[i].text,credits[i].big,shade);
			}
		flip();
		i = readkey();
		if (t > SECS(1) && (i == K_ESC || i == K_ENTER || i == K_KPENTER || i == K_SPACE)) break;
	}
	stopsong();
	waitrelease();
}

static void playgame(long loadslot)      // loadslot >= 0: empieza cargando esa partida
{
	int r;
	long i;
	health = 100; armor = 0; lives = 3; score = 0; nextlife = 10000;
	for(i=0;i<=NUMWEAPONS;i++) have[i] = magv[i] = 0;
	for(i=0;i<NUMAMMO;i++) ammov[i] = 0;
	have[W_KNIFE] = 1;                    // se empieza con el cuchillo y la ballesta
	have[W_XBOW] = 1; magv[W_XBOW] = wmagsize[W_XBOW]; ammov[A_BOLTS] = 24; curweap = W_XBOW;
	if (allweapons)
	{
		for(i=1;i<=NUMWEAPONS;i++) { have[i] = 1; magv[i] = wmagsize[i]; }
		for(i=0;i<NUMAMMO;i++) ammov[i] = ammomax[i];
	}
	// se pasa de un nivel al siguiente con la vida, el escudo, las armas y la munición que se tengan
	for(level=firstlevel;level<NUMLEVELS;level++)
	{
		if (loadslot >= 0)
		{
			i = loadslot; loadslot = -1;
			if (loadgame(i) < 0) break;
			setmessage(levelname);
		}
		else if (startlevel() < 0) break;
		r = playlevel();
		stopsound("WIND"); stopsong();
		if (r == 1) levelcomplete();
		else if (r == 0) gameover();
		if (r != 1 || mapfile) break;
		if (level == NUMLEVELS-1) ending();
		doubletime = 0;
	}
	stopsong();
	if (score > record) { record = score; saverecord(); }
}

static long titleload = -1;         // la partida que se ha elegido cargar desde el título
static int titlescreen(void)        // 1 jugar, 0 salir
{
	char buf[40];
	long k;
	flushkeys();
	while (1)
	{
		drawtitlebg(0);
		drawtext(160,24,"THE FORTRESS",1,1);
		drawtext(160,36,"LA FUGA DEL CASTILLO",0,1);
		if ((totalclock/140)&1) drawtext(160,150,"PULSA ENTER PARA EMPEZAR",1,1);
		drawtext(160,136,"C: CARGAR PARTIDA",0,1);
		sprintf(buf,"RÉCORD: %ld",record); drawtext(160,166,buf,0,1);
		drawtext(160,178,"(C) 2026-2027 JON URRUTIA, JAVI URRUTIA",1,1);
		drawtext(160,189,"MOTOR BUILD (C) 1993-1997 KEN SILVERMAN",0,1);
		flip();
		while ((k = readkey()) != 0)
		{
			if (k == K_ENTER || k == K_KPENTER) { titleload = -1; return 1; }
			if (k == K_ESC) return 0;
			if (k == K_C && (titleload = slotmenu(0,0)) >= 0) return 1;
			flushkeys();
		}
	}
}

main(short int argc, char **argv)
{
	long k;
	initengine();
	pskybits = 2;                         // el cielo: cuatro teselas seguidas (SKY..SKY3) dan la vuelta
	for(k=0;k<4;k++) pskyoff[k] = (short)k;
	edroppic[0] = AMMO_BOLTS; edroppic[1] = AMMO_BULLETS; edroppic[2] = AMMO_SHELLS;
	edroppic[3] = AMMO_BULLETS; edroppic[4] = AMMO_TNT; edroppic[5] = AMMO_ROCKETS; edroppic[6] = AMMO_ROCKETS; edroppic[7] = AMMO_BOLTS;
	initkeys();
	inittimer();
	initsb(1,0,22050L,1,1,60,1);     // calidad alta: interpola (sin el siseo áspero del remuestreo)
	initfont();
	loadpics("tiles000.art");
	if (setgamemode(2,320L,200L) < 0)
	{
		uninitsb(); uninittimer(); uninitkeys(); uninitengine();
		printf("No se puede poner el modo de vídeo.\n");
		return 1;
	}
	setbrightness(0,&palette[0]);
	setview(0L,0L,319L,(long)VIEWY2);
	visibility = 512;
	loadrecord();
	loadconfig();
	for(k=1;k<argc;k++)
		if (stricmp(argv[k],"-armas") == 0 || stricmp(argv[k],"/armas") == 0) allweapons = 1;
		else if ((stricmp(argv[k],"-nivel") == 0 || stricmp(argv[k],"/nivel") == 0) && k+1 < argc)
			{ firstlevel = atol(argv[++k])-1; if (firstlevel < 0 || firstlevel >= NUMLEVELS) firstlevel = 0; }
		else mapfile = argv[k];

	while (titlescreen()) playgame(titleload);

	uninitsb();
	uninittimer();
	uninitkeys();
	uninitengine();
	setvmode(0x3);
	printf("THE FORTRESS - motor Build (c) 1993-1997 Ken Silverman, http://www.advsys.net/ken\n");
	return 0;
}
