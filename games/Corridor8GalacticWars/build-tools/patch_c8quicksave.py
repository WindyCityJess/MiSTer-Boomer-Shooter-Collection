"""Corridor 8: quick save (F6, the pad's L4/R4) before the save menu was ever opened read the
slot list that only MEN_saveGameOption fills in, and crashed on its null pointers (SIGSEGV in
MEN_getSaveName, SS1 2026-12-14). The list is now filled in on the first quick save too.
usage: patch_c8quicksave.py <tree>   (in q_c8full.sh; on a fresh tree)
WindyCityJess, 2026-12-14, developed with the assistance of AI."""
import os, sys
p = os.path.join(sys.argv[1], 'src', 'corr7men.c')
s = open(p, encoding='latin1', newline='').read()
head = 'int\nMEN_getSaveName(short pic,char *hdr)\n{'
body = '''     *ptr;

     strcpy(backup,saveNames[curSaveSpot]->label);'''
if s.count(head) != 1 or s.count(body) != 1:
    sys.exit('patch_c8quicksave: MEN_getSaveName not as expected')
init = '''static void
MEN_initSaveNames(void)            // the slot list, as MEN_saveGameOption fills it (2026-12-14)
{
     int  i;
     FILE *fp;

     for (i=0 ; i < NUMSAVESPOTS ; i++) {
          saveNames[i]=&saveGameNamesArr[i];
          saveNames[i]->label=saveGameName[i];
          sprintf(tempbuf,SAVENAMEFMT,i);
          if ((fp=fopen(tempbuf,"r+b")) != NULL) {
               GAM_fread(saveNames[i]->label,sizeof(char),MAXSAVENAMESIZE,fp);
               fclose(fp);
          }
          else {
               sprintf(tempbuf,"%-16s","EMPTY");
               strcpy(saveNames[i]->label,tempbuf);
          }
          saveNames[i]->active=1;
          saveNames[i]->type=MENUOPTION_RIGHTJUST;
          saveNames[i]->misc1=0;
          saveNames[i]->misc2=0;
          saveNames[i]->font=FONT_SMALLFONT;
     }
}

'''
s = s.replace(head, init + head)
s = s.replace(body, '''     *ptr;

     if (curSaveSpot < 0 || curSaveSpot >= NUMSAVESPOTS) {
          curSaveSpot=0;
     }
     if (saveNames[curSaveSpot] == NULL) {   // quick save before the save menu was opened
          MEN_initSaveNames();
     }
     strcpy(backup,saveNames[curSaveSpot]->label);''')
open(p, 'w', encoding='latin1', newline='').write(s)
print('patch_c8quicksave: done')
