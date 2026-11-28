/*+===================================================================
  File:      file.h

  Summary:   Declares file support for public and internal interfaces.

  Classes:   None.

  Functions: Interface declarations and inline definitions; see the declarations below.

  Origin:    Existing repository source in executor/src/include/rsys; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

#if !defined(__rsys_file__)
#define __rsys_file__

extern char* copystr(const char* name);
extern uint16 ROMlib_ufs_directory_count(const char* directory);
extern void ROMlib_ufs_volume_counts(const char* directory, uint32* files, uint32* directories);
/* Internal callers may omit unused child counts during catalog batches. */
extern int ROMlib_catalog_skip_counts;

#if !defined(USE_WINDOWS_NOT_MAC_TYPEDEFS_AND_DEFINES)

#include "rsys/filedouble.h"

/* #warning ioCompletion code isn't being called */

/*
 * Copyright 1986 - 1998 by Abacus Research and Development, Inc.
 * All rights reserved.
 *
 * $Id: file.h 63 2004-12-24 18:19:43Z ctm $
 */

#include "DeviceMgr.h"
#include "rsys/hook.h"
#include "rsys/drive_flags.h"

/* relative paths of the system folder */

#define SYSMACNAME "\006System"

typedef struct PACKED {
    LONGINT fd;
    LONGINT offset;
    LONGINT bsize;
    LONGINT maxbytes;
} hfs_access_t;

typedef struct PACKED {
    LONGINT flags;
    DrvQEl dq;
    Ptr devicename; /* "/usr"	"/dev/rfd0"	whatever */
    char* filler;
    INTEGER partition; /* for multiply partitioned drives */
    hfs_access_t hfs;  /* currently only for floppies -- ick */
} DrvQExtra;

extern INTEGER ROMlib_allocate_drive_number(void);

#define OURUFSDREF (-102)

extern int ROMlib_nosync;

#if !defined(VCBQHdr)
extern QHdr VCBQHdr, DrvQHdr;
extern HIDDEN_VCBPtr DefVCBPtr_H;
#endif

extern LONGINT DefDirID;

/* Internal structure of access path info */

#define fcdirty (1 << 7)
#define fcclump (1 << 6)
#define fcwriteprot (1 << 5)
#define fcsharedwrite (1 << 4)
#define fclockrange (1 << 2)
#define fcfisres (1 << 1)
#define fcwriteperm (1 << 0)

typedef struct PACKED {
    LONGINT fdfnum; /* LONGINT fcbFlNum */
    Byte fcflags;   /* Byte fcbMdRByt */
    Byte fcbTypByt;
    INTEGER fcbSBlk;
    LONGINT fcleof; /* LONGINT fcbEOF */
    LONGINT fcPLen;
    LONGINT fcbCrPs;
    PACKED_MEMBER(VCBPtr, fcvptr); /* VCB *fcbVPtr */
    PACKED_MEMBER(Ptr, fcbBfAdr);
    INTEGER fcbFlPos;
    LONGINT fcbClmpSize;
    LONGINT fcfd;    /* instead of: LONGINT fcbBTCBPtr	PACKED; */
    LONGINT zero[3]; /* these three fields are fcbExtRec */
    LONGINT fcbFType;
    LONGINT hiddenfd; /* instead of LONGINT fcbCatPos */
    LONGINT fcparid;  /* LONGINT fcbDirID */
    Byte fcname[32];  /* Str31 fcbCName */
} fcbrec;

enum {
    file_access_read = 1,
    file_access_write = 2,
    file_deny_read = 0x10,
    file_deny_write = 0x20,
    file_open_regular = -1,
};

extern OSErr ROMlib_check_fork_sharing(VCB* volume, LONGINT file_id, bool resource, int modes,
                                     SignedByte* permission, INTEGER* existing);
extern void ROMlib_record_fork_access(INTEGER reference, int modes, SignedByte permission, bool writable);
extern bool ROMlib_fork_access_allowed(INTEGER reference, unsigned access);
extern OSErr ROMlib_ufs_open_deny(HParmBlkPtr pb, bool resource, int modes);
extern OSErr ROMlib_open_empty_fork(fcbrec* fp, const char* path);
extern void ROMlib_close_empty_fork(fcbrec* fp);
extern boolean_t ROMlib_empty_fork_p(fcbrec* fp);

#define NFCB 348 /* should be related to NOFILE */

typedef struct PACKED {
    INTEGER nbytes;
    fcbrec fc[NFCB];
} fcbhidden;

#define ROMlib_fcblocks (((fcbhidden*)MR(FCBSPtr))->fc)

typedef struct PACKED { /* add new elements to the beginning of this struct */
    LONGINT magicword;
    FInfo FndrInfo;
    LONGINT LgLen;
    LONGINT RLgLen;
    LONGINT CrDat;
} hiddeninfo;

typedef struct {
    LONGINT dirid;
    INTEGER filesystemlen;
    unsigned char hostnamelen;
    char hostnameandroot[1]; /* potentially many more */
} rkey_t;

typedef struct {
    LONGINT parid;
    char path[1]; /* potentially many more */
} rcontent_t;

#define FILLOCK 1 /* dirflags & FILLOCK tell whether file is locked */

#define VOLCHAR ':'

typedef enum { DataFork, ResourceFork } ForkType;

typedef enum { File, Directory } FOrDType;

typedef enum { Get, Set } GetOrSetType;

typedef enum { CatMove, FRename, HRename, MoveRename } MoveOrRenameType;

typedef enum { Lock, Unlock } LockOrUnlockType;

/* Note below:  No WDIndex because the paramBlock for PBGetWDInfo is weird */
typedef enum { NoIndex, VolIndex, FDirIndex, FCBIndex, IGNORENAME } IndexType;

#if defined(NDEBUG)
#define BADRETURNHOOK(err)
#else /* !defined(NDEBUG) */
#define BADRETURNHOOK(err) \
    if (err != noErr)      \
    ROMlib_hook(file_badreturn)
#endif /* !defined(NDEBUG) */

#if defined(CYGWIN32) && defined(SDL) && defined(SYN68K)
extern int ROMlib_ppc_completion(void*, void*);
#define CALLCOMPLETION_CODE(pb, compp)                                      \
    do {                                                                    \
        if (!ROMlib_ppc_completion((compp), (pb)))                          \
            CALL_EMULATOR((syn68k_addr_t)US_TO_SYN68K((uintptr_t)(compp))); \
    } while (0)
#else
#define CALLCOMPLETION_CODE(pb, compp) CALL_EMULATOR((syn68k_addr_t)US_TO_SYN68K((uintptr_t)(compp)))
#endif

#define CALLCOMPLETION(pb, compp, err)                                          \
    do {                                                                        \
        LONGINT saved0, saved1, saved2, saved3, savea0, savea1, savea2, savea3; \
                                                                                \
        saved0 = EM_D0;                                                         \
        saved1 = EM_D1;                                                         \
        saved2 = EM_D2;                                                         \
        saved3 = EM_D3;                                                         \
        savea0 = EM_A0;                                                         \
        savea1 = EM_A1;                                                         \
        savea2 = EM_A2;                                                         \
        savea3 = EM_A3;                                                         \
        EM_A0 = (LONGINT)(long)US_TO_SYN68K(pb);                                \
        EM_D0 = err;                                                            \
        CALLCOMPLETION_CODE(pb, compp);                                         \
        EM_D0 = saved0;                                                         \
        EM_D1 = saved1;                                                         \
        EM_D2 = saved2;                                                         \
        EM_D3 = saved3;                                                         \
        EM_A0 = savea0;                                                         \
        EM_A1 = savea1;                                                         \
        EM_A2 = savea2;                                                         \
        EM_A3 = savea3;                                                         \
    } while (0)

#define FAKEASYNC(pb, a, err)                                              \
    do {                                                                   \
        ((ParmBlkPtr)(pb))->ioParam.ioResult = CW(err);                    \
        if (err != noErr)                                                  \
            warning_trap_failure("%d", err);                               \
        BADRETURNHOOK(err);                                                \
        if (a) {                                                           \
            register ProcPtr compp;                                        \
                                                                           \
            if ((compp = PPR(((ParmBlkPtr)(pb))->ioParam.ioCompletion))) { \
                CALLCOMPLETION(pb, compp, err);                            \
            }                                                              \
        }                                                                  \
        return err;                                                        \
    } while (0)

#if !defined(NO_ROMLIB)
extern fcbrec* PRNTOFPERR(INTEGER prn, OSErr* errp);
#endif /* !NO_ROMLIB */

#define ATTRIB_ISLOCKED (1 << 0)
#define ATTRIB_RESOPEN (1 << 2)
#define ATTRIB_DATAOPEN (1 << 3)
#define ATTRIB_ISADIR (1 << 4)
#define ATTRIB_ISOPEN (1 << 7)

#define RESOURCEDIR ".Rsrc/"
#define RESOURCEDIRNOSLASH ".Rsrc"
#define RESOURCEPREAMBLE 512
#define HIDDENOFFSET (RESOURCEPREAMBLE - sizeof(hiddeninfo))
#define MAGICWORD 0x41524449

#define CHEATDIR __cheatdir

#define INODEMAP "inodemap"

typedef struct hashlink_str {
    struct hashlink_str* next;
    LONGINT dirid;
    LONGINT parid;
    char* dirname;
} hashlink_t;

typedef struct PACKED {
    VCB vcb;
    char* unixname;
    char* filler;

    union {
        struct PACKED {
            LONGINT ino;
            LONGINT nhashentries;
            hashlink_t** hashtable;
            char* filler2;
        } ufs;

        hfs_access_t hfs;
    } u;
    boolean_t custom_icons_disabled;
} VCBExtra;

enum {
    bHasBlankAccessPrivileges = 4,
    bHasBtreeMgr,
    bHasFileIDs,
    bHasCatSearch,
    bHasUserGroupList,
    bHasPersonalAccessPrivileges,
    bHasFolderLock,
    bHasShortName,
    bHasDesktopMgr,
    bHasMoveRename,
    bHasCopyFile,
    bHasOpenDeny,
    bHasExtFSVol,
    bNoSysDir,
    bAccessCntl,
    bNoBootBlks,
    bNoDeskItems,
    bNoSwitchTo = 25,
    bTrshOffLine,
    bNoLclSync,
    bNoVNEdit,
    bNoMiniFndr,
    bLocalWList,
    bLimitFCBs,
};

typedef struct PACKED {
    INTEGER vMVersion;
    ULONGINT vMAttrib;
    LONGINT vMLocalHand;
    LONGINT vMServerAdr;
    LONGINT vMVolumeGrade;
    INTEGER vMForeignPrivID;
} getvolparams_info_t;

#define HARDLOCKED (1 << 7)
#define SOFTLOCKED (1 << 15)
#define volumenotlocked(vp) \
    (Cx(((VCB*)vp)->vcbAtrb) & SOFTLOCKED ? vLckdErr : (Cx(((VCB*)vp)->vcbAtrb) & HARDLOCKED ? wPrErr : noErr))

#define FORKOFFSET ROMlib_FORKOFFSET

#if !defined(L_INCR)
#define L_INCR 1
#endif /* L_INCR */

#if !defined(L_SET)
#define L_SET 0
#endif /* L_SET */

#if !defined(L_XTND)
#define L_XTND 2
#endif /* L_XTND */

#define NEEDTOMAP(c)                                                                                            \
    ({                                                                                                          \
        unsigned char _ch;                                                                                      \
                                                                                                                \
        _ch = c;                                                                                                \
                                                                                                                \
        ((_ch != '\r' && _ch != '?') || !netatalk_conventions_p || apple_double_quote_char != ':') &&           \
            (_ch == '\\' || _ch == '%' || _ch == '*' || _ch == '?' || _ch == '"' || _ch == '<' || _ch == '>' || \
             _ch == '|' || _ch == '/' || _ch < ' ' || _ch >= 0x7f);                                             \
    })

/*
 * TODO: Below we check for non-zero
 *	 ioFDirIndex.  It should probably be a check for positive.  We
 *	 should also check into what we do when the first byte is zero.
 */

#define UPDATE_IONAMEPTR_P(pb) (PP_RAW((pb).ioNamePtr) && ((pb).ioFDirIndex != 0 || !PPR((pb).ioNamePtr)[0]))

/* After a pathname has been normalized, the offset of the first
   slash.  It's 2 under DOS because a normalized path is, e.g., C:/etc */

#if defined(CYGWIN32)
enum { SLASH_CHAR_OFFSET = 2 };
#else
enum { SLASH_CHAR_OFFSET = 0 };
#endif

extern StringPtr ROMlib_exefname;
extern char* ROMlib_exeuname;

#if !defined(__STDC__)
extern LONGINT ROMlib_FORKOFFSET();
extern OSErr ROMlib_seteof();
extern OSErr ROMlib_geteofostype();
extern OSErr ROMlib_nami();
extern int ROMlib_mkresdir();
extern OSErr ROMlib_maperrno();
extern VCB* ROMlib_breakoutioname();
extern void ROMlib_fillkeycontent();
extern OSErr ROMlib_PBMoveOrRename();
extern OSErr ROMlib_PBGetSetFInfoD();
extern OSErr ROMlib_driveropen();
extern OSErr ROMlib_dispatch();
extern char* ROMlib_resname();
extern datum ROMlib_dbm_fetch();
extern BOOLEAN ROMlib_dbm_store();
extern void ROMlib_dbm_open();
extern void ROMlib_dbm_close();
extern DrvQExtra* ROMlib_addtodq();
#else /* __STDC__ */
extern LONGINT ROMlib_FORKOFFSET(fcbrec* fp);
extern void ROMlib_forget_fork_offset(fcbrec* fp);
extern OSErr ROMlib_seteof(fcbrec* fp);
extern OSErr ROMlib_geteofostype(fcbrec* fp);
extern OSErr ROMlib_nami(ParmBlkPtr pb, LONGINT dir, IndexType indextype, char** pathname, char** filename,
                         char** endname, BOOLEAN nodirs, VCBExtra** vcbpp, struct stat* sbufp);
extern int ROMlib_mkresdir(char* resname, char* datapathname, char* datafilename);
extern OSErr ROMlib_maperrno(void);
extern VCB* ROMlib_breakoutioname(ParmBlkPtr pb, LONGINT* diridp, char** therestp, BOOLEAN* fullpathp,
                                  BOOLEAN usedefault);

extern void ROMlib_fillkeycontent(datum* keyp, datum* contentp, char* path, VCBExtra* vcbp);
extern datum ROMlib_dbm_fetch(VCBExtra* vcbp, LONGINT dir);
extern BOOLEAN ROMlib_dbm_store(VCBExtra* vcbp, char* pathname, LONGINT* dirp, BOOLEAN verify_p);
extern void ROMlib_dbm_delete_inode(VCBExtra* vcbp, LONGINT inode);
extern void ROMlib_dbm_open(VCBExtra* vcbp);
extern void ROMlib_dbm_close(VCBExtra* vcbp);

extern OSErr ROMlib_PBMoveOrRename(ParmBlkPtr pb, BOOLEAN a, LONGINT dir, LONGINT newdir, char* newname,
                                   MoveOrRenameType op);
extern OSErr ROMlib_PBGetSetFInfoD(ParmBlkPtr pb, BOOLEAN a, GetOrSetType op, LONGINT* dir, BOOLEAN dodirs);
extern OSErr ROMlib_driveropen(ParmBlkPtr pbp, BOOLEAN a);
extern OSErr ROMlib_dispatch(ParmBlkPtr p, BOOLEAN async, DriverRoutineType routine, INTEGER trap);
extern char* ROMlib_resname(char* pathname, char* filename, char* endname);

extern DrvQExtra* ROMlib_addtodq(ULONGINT drvsize, const char* devicename, INTEGER partition, INTEGER drefnum,
                                 drive_flags_t flags, hfs_access_t* hfsp);

extern unsigned long ROMlib_destroy_blocks(syn68k_addr_t start, uint32 count, BOOLEAN flush_only_faulty_checksums);
extern void ROMlib_automount(char* path);
extern OSErr ROMlib_host_fsspec(char* path, FSSpec* spec);
extern OSErr ROMlib_file_complete(void* block, BOOLEAN asynchronous, OSErr status);
extern void ROMlib_volume_alias(const char* path, const char* alias_name);
extern void ROMlib_mount_compatible_directories(void);
extern void ROMlib_restore_host_volume_name(VCBExtra* volume);
extern OSErr ROMlib_rename_host_volume(VCBExtra* volume, StringPtr name);

extern Byte open_attrib_bits(LONGINT file_id, VCB* vcbp, INTEGER* refnump);

extern VCB* vlookupbyname(const char* namep, const char* endp);

#endif /* __STDC__ */

#if !defined(__STDC__)
extern OSErr ufsPBOpen();
extern OSErr ufsPBHOpen();
extern OSErr ufsPBOpenRF();
extern OSErr ufsPBHOpenRF();
extern OSErr ufsPBLockRange();
extern OSErr ufsPBUnlockRange();
extern OSErr ufsPBRead();
extern OSErr ufsPBWrite();
extern OSErr ufsPBGetFPos();
extern OSErr ufsPBSetFPos();
extern OSErr ufsPBGetEOF();
extern OSErr ufsPBSetEOF();
extern OSErr ufsPBAllocate();
extern OSErr ufsPBAllocContig();
extern OSErr ufsPBFlushFile();
extern OSErr ufsPBClose();
extern OSErr ufsPBCreate();
extern OSErr ufsPBHCreate();
extern OSErr ufsPBDirCreate();
extern OSErr ufsPBDelete();
extern OSErr ufsPBHDelete();
extern OSErr ufsPBGetCatInfo();
extern OSErr ufsPBSetCatInfo();
extern OSErr ufsPBCatMove();
extern OSErr ufsPBOpenWD();
extern OSErr ufsPBCloseWD();
extern OSErr ufsPBGetWDInfo();
extern OSErr ufsPBGetFInfo();
extern OSErr ufsPBHGetFInfo();
extern OSErr ufsPBSetFInfo();
extern OSErr ufsPBHSetFInfo();
extern OSErr ufsPBSetFLock();
extern OSErr ufsPBHSetFLock();
extern OSErr ufsPBRstFLock();
extern OSErr ufsPBHRstFLock();
extern OSErr ufsPBSetFVers();
extern OSErr ufsPBRename();
extern OSErr ufsPBHRename();
extern OSErr ufsPBGetFCBInfo();
extern OSErr ufsPBMountVol();
extern OSErr ufsPBGetVInfo();
extern OSErr ufsPBHGetVInfo();
extern OSErr ufsPBSetVInfo();
extern OSErr ufsPBGetVol();
extern OSErr ufsPBHGetVol();
extern OSErr ufsPBSetVol();
extern OSErr ufsPBHSetVol();
extern OSErr ufsPBFlushVol();
extern OSErr ufsPBUnmountVol();
extern OSErr ufsPBOffLine();
extern OSErr ufsPBEject();
#else
extern OSErr ufsPBOpen(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHOpen(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBOpenRF(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHOpenRF(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBLockRange(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBUnlockRange(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBRead(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBWrite(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBGetFPos(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBSetFPos(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBGetEOF(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBSetEOF(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBAllocate(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBAllocContig(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBFlushFile(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBClose(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBCreate(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHCreate(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBDirCreate(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBDelete(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHDelete(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBGetCatInfo(CInfoPBPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBSetCatInfo(CInfoPBPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBCatMove(CMovePBPtr ufsPB, BOOLEAN a);
extern OSErr ROMlib_ufs_move_rename(CopyParam* pb);
extern OSErr ufsPBOpenWD(WDPBPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBCloseWD(WDPBPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBGetWDInfo(WDPBPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBGetFInfo(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHGetFInfo(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBSetFInfo(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHSetFInfo(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBSetFLock(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHSetFLock(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBRstFLock(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHRstFLock(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBSetFVers(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBRename(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHRename(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBGetFCBInfo(FCBPBPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBMountVol(ParmBlkPtr ufsPB);
extern OSErr ufsPBGetVInfo(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHGetVInfo(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBSetVInfo(HParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBGetVol(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHGetVol(WDPBPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBSetVol(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBHSetVol(WDPBPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBFlushVol(ParmBlkPtr ufsPB, BOOLEAN a);
extern OSErr ufsPBUnmountVol(ParmBlkPtr ufsPB);
extern OSErr ufsPBOffLine(ParmBlkPtr ufsPB);
extern OSErr ufsPBEject(ParmBlkPtr ufsPB);
#endif

extern void ROMlib_fileinit(void);
extern BOOLEAN ROMlib_isresourcefork(const char* fullname);

#if !defined(NDEBUG)

extern void fs_err_hook(OSErr);

#else

#define fs_err_hook(x)

#endif

extern void HCreateResFile_helper(INTEGER vrefnum, LONGINT parid, Str255 name, OSType creator, OSType type,
                                  ScriptCode script);

extern OSErr FSReadAll(INTEGER rn, LONGINT* count, Ptr buffp);
extern OSErr FSWriteAll(INTEGER rn, LONGINT* count, Ptr buffp);

extern LONGINT ROMlib_magic_offset;

extern void convert_slashs_to_backslashs(char* p);

extern OSErr ROMlib_hiddenbyname(GetOrSetType gors, char* pathname, char* rpathname, Single_dates* datep, FInfo* finfop,
                                 FXInfo* fxinfop, LONGINT* lenp, LONGINT* rlenp);

extern unsigned char ROMlib_fromhex(unsigned char c);
#endif

#if !defined(ST_INO)
#define ST_INO(buf) ((buf).st_ino)
#endif

extern char* ROMlib_volumename;
extern INTEGER ROMlib_nextvrn;

#endif /* !defined(__rsys_file__) */
