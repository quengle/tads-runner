/******************************************************************************
 *                                                                            *
 * Copyright (C) 2006-2009 by Tor Andersson.                                  *
 *                                                                            *
 * This file is part of Gargoyle.                                             *
 *                                                                            *
 * Gargoyle is free software; you can redistribute it and/or modify           *
 * it under the terms of the GNU General Public License as published by       *
 * the Free Software Foundation; either version 2 of the License, or          *
 * (at your option) any later version.                                        *
 *                                                                            *
 * Gargoyle is distributed in the hope that it will be useful,                *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of             *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the              *
 * GNU General Public License for more details.                               *
 *                                                                            *
 * You should have received a copy of the GNU General Public License          *
 * along with Gargoyle; if not, write to the Free Software                    *
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA *
 *                                                                            *
 *****************************************************************************/

/*
  t23run.cpp - "command line" entrypoint for combined TADS 2/3 interpreter
*/

#include <stdlib.h>
#include <stdio.h>

#include "os.h"
#include "oshtml.h"
#include "osres.h"
#include "osstyles.h"
#include <string.h>

/* tads 2 headers */
#include "trd.h"

/* tads 3 headers */
#include "t3std.h"
#include "vmglob.h"
#include "vmerr.h"
#include "vmfile.h"
#include "vmsave.h"
#include "vmmain.h"
#include "vmvsn.h"
#include "vmmaincn.h"
#include "vmhostsi.h"

/* ------------------------------------------------------------------------ */

extern "C"
{
#include "glk.h"
#include "glkstart.h"
}

int tads_argc;
char **tads_argv;

/* ------------------------------------------------------------------------ */
/*
 *   quengle: autosave. the game's state goes to this file (the host keeps it, see bocfelDialog in host.js) before
 *   each line of input, and a continue restores it at startup with -r, which both vms support (adv3/adv.t then
 *   skip the intro and show where you were)
 */
static const char *quengle_autosave_path = "/autosave/tads.sav";
static int quengle_engine = 0;   /* 2 or 3 once a game is running */

extern "C" {
#include "voc.h"
#include "fio.h"
extern voccxdef *main_voc_ctx;
int out_quengle_html(void);
}

extern "C" void quengle_autosave(void)
{
    if (quengle_engine == 2)
    {
        if (main_voc_ctx)
        {
            /*
             *   html mode isn't in a tads 2 save: init turns it on (\H+),
             *   and a continue skips init. a file beside the save says it
             *   was on (ply.c turns it on again)
             */
            osfildef *hf;
            fiosav(main_voc_ctx, (char *)quengle_autosave_path, (char *)"/story/game.gam");
            if (out_quengle_html())
            {
                if ((hf = osfopwb("/autosave/tads.html", OSFTBIN)) != 0)
                {
                    osfwb(hf, "1", 1);
                    osfcls(hf);
                }
            }
            else if (osfacc("/autosave/tads.html") == 0)
                osfdel("/autosave/tads.html");
        }
    }
    else if (quengle_engine == 3)
    {
        CVmFile *file = 0;
        err_try
        {
            osfildef *fp = osfoprwtb(quengle_autosave_path, OSFTT3SAV);
            if (fp != 0)
            {
                file = new CVmFile();
                file->set_file(fp, 0);
                CVmSaveFile::save(vmg_ file, 0);
                delete file;
                file = 0;
            }
        }
        err_catch_disc
        {
            /* a failed autosave just leaves the last good one */
            if (file != 0)
                delete file;
        }
        err_end;
    }
}

glkunix_argumentlist_t glkunix_arguments[] =
{
    { (char *) "-nohtml", glkunix_arg_NoValue, (char *) "-nohtml: Text only: no HTML, pictures, sounds or links." },
    { (char *) "", glkunix_arg_ValueFollows, (char *) "filename: The game file to load." },
    { NULL, glkunix_arg_End, NULL }
};

extern "C" int glkunix_startup_code(glkunix_startup_t *data)
{
    int i, n;

    /*
     *   -nohtml is ours, not the engines': take it out, so that they never
     *   see an option they don't know
     */
    for (i = n = 0 ; i < data->argc ; ++i)
    {
        if (i != 0 && strcmp(data->argv[i], "-nohtml") == 0)
            osglk_set_html(0);
        else
            data->argv[n++] = data->argv[i];
    }
    data->argc = n;

    tads_argc = data->argc;
    tads_argv = data->argv;
    return TRUE;
}

/* ------------------------------------------------------------------------ */
/*
 *   Invoke the tads 2 main entrypoint with the given command-line arguments 
 */
static int main_t2(int argc, char **argv)
{
    int stat;

#ifdef GARGLK
    garglk_set_program_name("TADS " TADS_RUNTIME_VERSION);
    char *s;
    s = strrchr(argv[1], '/');
    if (!s) s = strrchr(argv[1], '\\');
    garglk_set_story_name(s ? s + 1 : argv[1]);
#endif

    /* initialize the OS layer */
    os_init(&argc, argv, 0, 0, 0);

    /* install the break handler */
    os_instbrk(1);

#ifdef SPATTERLIGHT
    /*
     *   The engine takes argv[0] as the program's path, and looks for its own
     *   files in that folder (os_locate).  Have it look beside the game rather
     *   than in the app.
     */
    argv[0] = argv[1];
#endif


    /* invoke the tads 2 main entrypoint */
    /* the appctx hears where the game's resources are (osres.c) */
    stat = os0main2(argc, argv, trdmain, "", 0, osres_t2_appctx());

    /* done with the break handler */
    os_instbrk(0);

    /* uninitialize the OS layer */
    os_uninit();

    /* return the status */
    return stat;
}

/* ------------------------------------------------------------------------ */
/*
 *   The T3 host interface, which also tells osres.c where the game's
 *   resources are
 */
class CVmHostIfcGlk: public CVmHostIfcStdio
{
public:
    CVmHostIfcGlk(const char *argv0) : CVmHostIfcStdio(argv0) { }

    virtual void set_image_name(const char *fname)
    {
        CVmHostIfcStdio::set_image_name(fname);
        osres_set_file(0, fname);
    }

    virtual int add_resfile(const char *fname)
    {
        int fileno = CVmHostIfcStdio::add_resfile(fname);
        osres_set_file(fileno, fname);
        return fileno;
    }

    virtual void add_resource(unsigned long ofs, unsigned long siz,
                              const char *resname, size_t resnamelen,
                              int fileno)
    {
        CVmHostIfcStdio::add_resource(ofs, siz, resname, resnamelen, fileno);
        osres_add(fileno, ofs, siz, resname, resnamelen);
    }

    virtual void add_resource(const char *fname, size_t fnamelen,
                              const char *resname, size_t resnamelen)
    {
        CVmHostIfcStdio::add_resource(fname, fnamelen, resname, resnamelen);
        osres_add_link(fname, fnamelen, resname, resnamelen);
    }
};

/* ------------------------------------------------------------------------ */
/*
 *   Invoke the T3 VM with the given command-line arguments
 */
static int main_t3(int argc, char **argv)
{
    CVmMainClientConsole clientifc;
    int stat;
    CVmHostIfc *hostifc = new CVmHostIfcGlk(argv[0]);

#ifdef GARGLK
    garglk_set_program_name("TADS " T3VM_VSN_STRING);
    char *s;
    s = strrchr(argv[1], '/');
    if (!s) s = strrchr(argv[1], '\\');
    garglk_set_story_name(s ? s + 1 : argv[1]);
#endif

    /* 
     *   Initialize the OS layer.  The game's filename is on the command
     *   line, so there's no need to ask the OS layer to try to get
     *   us a filename to run: pass in null for the prompt and filename
     *   buffer.  
     */
    oshtml_set_tads3(1);
    os_init(&argc, argv, 0, 0, 0);

    /* invoke the basic entrypoint */
    stat = vm_run_image_main(&clientifc, "t3run", argc, argv,
                             TRUE, FALSE, hostifc);

    /* uninitialize the OS layer */
    os_uninit();

    /* done with the host interface */
    delete hostifc;

    /* show any unfreed memory */
    t3_list_memory_blocks(0);

    /* exit with status code */
    os_term(stat);

    /* we shouldn't get here, but in case os_term doesn't really exit... */
    return stat;
}

/* ------------------------------------------------------------------------ */
/*
 *   Main entrypoint 
 */

void glk_main(void)
{
    int stat;
    static const char *defexts[] = { "gam", "t3" };
    char prog_arg[OSFNMAX];
    char fname[OSFNMAX];
    int engine_ver;

    int argc = tads_argc;
    char **argv = tads_argv;

    winid_t mainwin;
    char buf[256];
    char copyright[512];
    char errorload[512];

#ifdef GARGLK
    garglk_set_program_name("TADS " TADS_RUNTIME_VERSION " / " T3VM_VSN_STRING);
    garglk_set_program_info(
                "TADS Interpreter by Michael J. Roberts\n"
                "TADS 2 VM version " TADS_RUNTIME_VERSION "\n"
                "T3 VM version " T3VM_VSN_STRING "\n"
                "Gargoyle port by Tor Andersson\n"
    );
#endif

    /* 
     *   if one of our special usage message arguments was given, show the
     *   usage 
     */
    if (argc == 2 && stricmp(argv[1], "-help2") == 0)
    {
        /* invoke the tads 2 main entrypoint with no arguments */
        main_t2(1, argv);
        
        /* that's all we need to do with this option */
        os_term(OSEXSUCC);
    }
    else if (argc == 2 && stricmp(argv[1], "-help3") == 0)
    {
        /* invoke the tads 3 main entrypoint with no arguments */
        main_t3(1, argv);
        
        /* that's all we need to do with this option */
        os_term(OSEXSUCC);
    }

    /* look at the arguments and try to find the program name */
    if (!vm_get_game_arg(argc, argv, prog_arg, sizeof(prog_arg), &engine_ver))
    {
        /* 
         *   there's no game file name specified or implied - show the
         *   generic combined v2/v3 usage message 
         */
        mainwin = glk_window_open(0, 0, 0, wintype_TextBuffer, 0);
        glk_set_window(mainwin);

         /* copyright-date-string */
        snprintf(copyright, sizeof(copyright),
                 "TADS Interpreter - "
                 "Copyright (c) 1993, 2004 Michael J. Roberts\n"
                 "TADS 2 VM version " TADS_RUNTIME_VERSION " / "
                 "T3 VM version " T3VM_VSN_STRING "\n\n");
        glk_put_string(copyright);

        snprintf(errorload, sizeof(errorload),
                 "Error: you didn't specify a game file name on the command "
                 "line, or the command "
                 "options are incorrect. You must specify the name of "
                 "the game file you would "
                 "like to run.\n"
                 "\n"
                 "If you'd like a list of command-line options for TADS 2 "
                 "games, specify -help2 "
                 "instead of giving a game file name. Or, if you'd like a "
                 "list of command-line "
                 "options for TADS 3, specify -help3.\n");
        glk_put_string(errorload);

        /* pause (if desired by OS layer) and exit */
        os_expause();
        os_term(OSEXFAIL);
    }

    /* determine the type of the game we have */
    engine_ver = vm_get_game_type(prog_arg, fname, sizeof(fname),
                                  defexts,
                                  sizeof(defexts)/sizeof(defexts[0]));

    /* the styles must be chosen before os_init opens the first window */
    if (engine_ver == VM_GGT_TADS2 || engine_ver == VM_GGT_TADS3)
        osstyles_choose(fname);

    /* presume failure */
    stat = OSEXFAIL;

    /* quengle: continue from the autosave, if there is one: -r before the game file */
    char *restore_argv[64];
    if (osfacc(quengle_autosave_path) == 0 && argc > 1 && argc < 60)
    {
        int n = 0;
        restore_argv[n++] = argv[0];
        /* t3's file safety blocks reading outside the game's folder: let it read (level 1), writes stay in the
           sandbox (2). our own autosave writes don't go through it */
        if (engine_ver == VM_GGT_TADS3)
            restore_argv[n++] = (char *)"-s12";
        restore_argv[n++] = (char *)"-r";
        restore_argv[n++] = (char *)quengle_autosave_path;
        for (int i = 1; i < argc; i++)
            restore_argv[n++] = argv[i];
        argc = n;
        restore_argv[argc] = 0;
        argv = restore_argv;
    }

    /* see what we have */
    switch(engine_ver)
    {
        case VM_GGT_TADS2:
            /* run the game using the TADS 2 engine */
            quengle_engine = 2;
            stat = main_t2(argc, argv);
            break;

        case VM_GGT_TADS3:
            /* run the game using the TADS 3 engine */
            quengle_engine = 3;
            stat = main_t3(argc, argv);
            break;

        case VM_GGT_INVALID:
            /* invalid file type */
            snprintf(buf, sizeof(buf),
                     "The file you have selected (%s) is not a valid game file.\n",
                     fname);
            mainwin = glk_window_open(0, 0, 0, wintype_TextBuffer, 0);
            glk_set_window(mainwin);
            glk_put_string(buf);
            break;

        case VM_GGT_NOT_FOUND:
            /* file not found */
            snprintf(buf, sizeof(buf), "The game file (%s) cannot be found.\n", prog_arg);
            mainwin = glk_window_open(0, 0, 0, wintype_TextBuffer, 0);
            glk_set_window(mainwin);
            glk_put_string(buf);
            break;

        case VM_GGT_AMBIG:
            /* ambiguous file */
            snprintf(buf, sizeof(buf), "The game file (%s) cannot be found exactly as given, "
                         "but multiple game "
                         "files with this name and different default suffixes "
                         "(.gam, .t3) exist. "
                         "Please specify the full name of the file, including the "
                         "suffix, that you "
                         "wish to use.\n",
                    prog_arg);
            mainwin = glk_window_open(0, 0, 0, wintype_TextBuffer, 0);
            glk_set_window(mainwin);
            glk_put_string(buf);
            break;
    }

    /* pause (if desired by OS layer) and terminate with our status code */
    os_expause();
    os_term(stat);
}

