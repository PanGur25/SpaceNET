// This file added in headers queue
// File: "Sources.h"

namespace GOTHIC_ENGINE {

	MyPrint print;
	PFXManager pfxManager;
	SpacerApp theApp;
	KeysManager keys;
	MatManager mm;
	MatFilter mf;



  static HMODULE GetEditorModule()
  {
	  HMODULE h = NULL;
	  GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&GetEditorModule, &h);
	  return h;
  }

  static CString GetEditorFolder()
  {
	  char path[MAX_PATH] = { 0 };
	  GetModuleFileNameA(GetEditorModule(), path, MAX_PATH);
	  char* slash = strrchr(path, '\\');
	  if (slash) slash[1] = 0;
	  return path;
  }

  // Adds the editor to the Union plugin list, as if Union had loaded it from Autorun
  static void RegisterPlugin()
  {
	  struct TPluginEntry // same layout as CPlugin, its constructor is private
	  {
		  CStringA name;
		  HPLUGIN module;
	  };

	  if (CPlugin::FindModule("SpacerUnionNet.dll")) return;

	  TPluginEntry* entry = new TPluginEntry();
	  entry->name = "SpacerUnionNet.dll";
	  entry->module = (HPLUGIN)GetEditorModule();
	  const_cast<CList<CPlugin>&>(CPlugin::GetPluginList()).Insert((CPlugin*)entry);
  }

  // The editor takes files from _work first and only the missing ones from *.vdf. Otherwise a saved world is
  // opened from worlds.vdf in its old state. The exceptions:
  //   - fonts go to the archives first: they belong to the interface, _work may have old ones without the
  //     national letters
  //   - a damaged file is replaced by its copy from the archives. Without a copy the file is treated as
  //     missing and the info window tells about it: the engine stops with an assertion on such files
  // The option -vdfs:physicalfirst of Gothic 1 and 2 has no such exceptions, and the Sequel has no option.

  static CRITICAL_SECTION damagedLock; // textures are loaded by another thread
  static std::vector<std::string> damagedKnown, damagedNew;

  // Compiled models and animations are a chain of chunks (WORD id, DWORD size, data), which must end exactly
  // at the end of the file. Returns the id of the first chunk, or 0 if the format is not checked
  static WORD GetChunkId(const char* ext)
  {
	  static const struct { const char* ext; WORD id; } list[] = {
		  { "MRM", 0xB100 }, { "MSH", 0xB000 }, { "MDM", 0xD000 }, { "MDH", 0xD100 },
		  { "MDL", 0xD100 }, { "MMB", 0xE000 }, { "MAN", 0xA000 } };

	  for (int i = 0; i < sizeof(list) / sizeof(list[0]); i++)
		  if (!_stricmp(ext, list[i].ext)) return list[i].id;
	  return 0;
  }

  static bool IsDamagedOnDisk(char* path, const char* ext)
  {
	  WORD id = GetChunkId(ext);
	  bool texture = !_stricmp(ext, "TEX");

	  if (!id && !texture) return false;

	  long handle = vdf_fopen(path, VDF_PHYSICAL);
	  if (handle < 0) return false; // not on the disk

	  long size = vdf_ffilesize(handle);
	  BYTE head[6];
	  bool good = size > (long)sizeof(head);

	  if (texture)
	  {
		  good = good && vdf_fread(handle, (HBuffer)head, 4) == 4 && !memcmp(head, "ZTEX", 4);
	  }
	  else for (long pos = 0; good && pos < size; )
	  {
		  long left = size - pos - (long)sizeof(head); // size of the data after this header

		  good = left >= 0 && vdf_fseek(handle, pos) >= 0 && vdf_fread(handle, (HBuffer)head, 6) == 6
			  && (pos > 0 || *(WORD*)head == id) && *(DWORD*)(head + 2) <= (DWORD)left;

		  if (good) pos += (long)sizeof(head) + *(long*)(head + 2);
	  }

	  vdf_fclose(handle);
	  return !good;
  }

  static void AddDamaged(const char* path)
  {
	  EnterCriticalSection(&damagedLock);
	  if (std::find(damagedKnown.begin(), damagedKnown.end(), path) == damagedKnown.end())
	  {
		  damagedKnown.push_back(path);
		  damagedNew.push_back(path);
	  }
	  LeaveCriticalSection(&damagedLock);
  }

  // Not printed at once: the file may be opened while the stack of the interface is in use
  static void PrintDamaged()
  {
	  std::vector<std::string> list;

	  EnterCriticalSection(&damagedLock);
	  list.swap(damagedNew);
	  LeaveCriticalSection(&damagedLock);

	  for (size_t i = 0; i < list.size(); i++)
		  PrintInfoWinMessage(zSTRING(GetLang("MSG_DAMAGED_FILE")) + ": " + list[i].c_str(), "#FF0000");
  }

  // zFILE_VDFS::Exists and Open get the mode from the virtual GetMode, it is replaced in the vtable
  static long __fastcall GetMode_DiskFirst(zFILE_VDFS* file)
  {
	  long mode = *(long*)((BYTE*)file + 0x90);

	  if (mode != (VDF_VIRTUAL | VDF_PHYSICAL)) return mode;

	  const char* name = file->filename.ToChar();
	  const char* ext = file->ext.ToChar();

	  if (name && !_strnicmp(name, "FONT_", 5)) return mode;
	  if (ext && *ext == '.') ext++;

	  if (ext && *ext)
	  {
		  zSTRING path = file->GetFullPath();

		  if (IsDamagedOnDisk(path.ToChar(), ext))
		  {
			  if (!(vdf_fexists(path.ToChar(), VDF_VIRTUAL) & VDF_VIRTUAL)) AddDamaged(path.ToChar());
			  return VDF_VIRTUAL;
		  }
	  }

	  return mode | VDF_PHYSICALFIRST;
  }

  static void SetDiskFirst()
  {
	  InitializeCriticalSection(&damagedLock);

#if ENGINE == Engine_G1
	  DWORD* slot = (DWORD*)0x007D1734;
	  const DWORD original = 0x0043F230;
#elif ENGINE == Engine_G1A
	  DWORD* slot = (DWORD*)0x0081470C;
	  const DWORD original = 0x00444620;
#elif ENGINE == Engine_G2A
	  DWORD* slot = (DWORD*)0x0082F81C;
	  const DWORD original = 0x00443140;
#endif
	  DWORD protect;

	  if (*slot != original || !VirtualProtect(slot, sizeof(DWORD), PAGE_READWRITE, &protect))
	  {
		  MessageBox(0, "Worlds will be opened from worlds.vdf, not from _work.\nDo not save over a world which is in the archive.", "SpaceNet", MB_ICONWARNING);
		  return;
	  }

	  *slot = (DWORD)&GetMode_DiskFirst;
	  VirtualProtect(slot, sizeof(DWORD), protect, &protect);
  }

  void Game_Entry() {
	  SetDiskFirst();
	 // cmd << "Game_Entry" << endl;

	  // The DLLs are unpacked by SpaceNet.exe into one folder and are not known to Union,
	  // so the neighbours are loaded from there by full path
	  CString folder = GetEditorFolder();

	  theApp.module = LoadLibraryA(folder + INTERFACE_DLL_NAME);

	  if (!theApp.module)
	  {
		  MessageBox(0, "Can't load SpacerUnionInterface.dll (.NET Framework 4 is required)", "SpaceNet", MB_ICONERROR);
		  exit(0);
	  }

	  (voidFuncPointer)GetProcAddress(theApp.module, "UI_Initialize")();

	  // the controller looks for the editor with CPlugin::FindModule
	  RegisterPlugin();
	  LoadLibraryA(folder + "ZWE_CONTROLLER.dll");

  }

  void Game_Init() {
	  //cmd << "Game_Init" << endl;
	  theApp.Init();
      report.Init();
  }

  void Game_Exit() {
  }

  void Game_Loop() {
	  //cmd << "Game_Loop" << endl;
	  theApp.PluginLoop();
	  PrintDamaged();
  }

  // Information about current saving or loading world
  TSaveLoadGameInfo& SaveLoadGameInfo = UnionCore::SaveLoadGameInfo;

  void Game_SaveBegin() {
  }

  void Game_SaveEnd() {
  }

  void LoadBegin() {

	  if (!player && theApp.options.GetIntVal("bAddPlayerForPlugins"))
	  {
		 cmd << "Player pointer init" << endl;
		 oCNpc::player = (oCNpc*)ogame->GetGameWorld()->CreateVob(zVOB_TYPE_NSC, parser->GetIndex("PC_HERO"));
		 player->dontWriteIntoArchive = true;
		 player->SetSleeping(TRUE);
		 player->SetPhysicsEnabled(FALSE);
		 player->SetMovLock(TRUE);
		 player->ai_disabled = true;
		 oCNpc::player->GetModel();

		 player->RemoveVobFromWorld();
		 player->Disable();
		 
	  }
	  
  }

  void LoadEnd() {

	  
	  
  }

  void Game_LoadBegin_NewGame() {
    LoadBegin();
  }

  void Game_LoadEnd_NewGame() {
    LoadEnd();
  }

  void Game_LoadBegin_SaveGame() {
    LoadBegin();
  }

  void Game_LoadEnd_SaveGame() {
    LoadEnd();
  }

  void Game_LoadBegin_ChangeLevel() {
    LoadBegin();
  }

  void Game_LoadEnd_ChangeLevel() {
    LoadEnd();
  }

  void Game_LoadBegin_Trigger() {
  }
  
  void Game_LoadEnd_Trigger() {
  }
  
  void Game_Pause() {
  }
  
  void Game_Unpause() {
  }
  
  void Game_DefineExternals() {
  }

  /*
  Functions call order on Game initialization:
    - Game_Entry           * Gothic entry point
    - Game_DefineExternals * Define external script functions
    - Game_Init            * After DAT files init
  
  Functions call order on Change level:
    - Game_LoadBegin_Trigger     * Entry in trigger
    - Game_LoadEnd_Trigger       *
    - Game_Loop                  * Frame call window
    - Game_LoadBegin_ChangeLevel * Load begin
    - Game_SaveBegin             * Save previous level information
    - Game_SaveEnd               *
    - Game_LoadEnd_ChangeLevel   *
  
  Functions call order on Save game:
    - Game_Pause     * Open menu
    - Game_Unpause   * Click on save
    - Game_Loop      * Frame call window
    - Game_SaveBegin * Save begin
    - Game_SaveEnd   *
  
  Functions call order on Load game:
    - Game_Pause              * Open menu
    - Game_Unpause            * Click on load
    - Game_LoadBegin_SaveGame * Load begin
    - Game_LoadEnd_SaveGame   *
  */

#define AppDefault True
  CApplication* lpApplication = !CHECK_THIS_ENGINE ? Null : CApplication::CreateRefApplication(
    Enabled( AppDefault ) Game_Entry,
    Enabled( AppDefault ) Game_Init,
    Enabled( AppDefault ) Game_Exit,
    Enabled( AppDefault ) Game_Loop,
    Enabled( AppDefault ) Game_SaveBegin,
    Enabled( AppDefault ) Game_SaveEnd,
    Enabled( AppDefault ) Game_LoadBegin_NewGame,
    Enabled( AppDefault ) Game_LoadEnd_NewGame,
    Enabled( AppDefault ) Game_LoadBegin_SaveGame,
    Enabled( AppDefault ) Game_LoadEnd_SaveGame,
    Enabled( AppDefault ) Game_LoadBegin_ChangeLevel,
    Enabled( AppDefault ) Game_LoadEnd_ChangeLevel,
    Enabled( AppDefault ) Game_LoadBegin_Trigger,
    Enabled( AppDefault ) Game_LoadEnd_Trigger,
    Enabled( AppDefault ) Game_Pause,
    Enabled( AppDefault ) Game_Unpause,
    Enabled( AppDefault ) Game_DefineExternals
  );
}