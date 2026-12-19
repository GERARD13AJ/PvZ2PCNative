# Comparación de registros: 13.5.2 (arranque) vs 8.8.1 (arranque)

## Sesiones

| Campo | 13.5.2 (arranque) | 8.8.1 (arranque) |
|---|---|---|
| Versión del juego | `13.5.2-row-arm32` | `8.8.1-row-arm32` |
| Motor | `M0.8.55 (build m0855)` | `M0.8.55 (build m0855)` |
| Sesión | `09f15874` | `3b7773c6` |
| Eventos | 6117 | 6497 |
| Duración (s) | 51.160628 | 33.7421709 |
| Fotograma máximo | 1212 | 702 |
| Coste del log (ms) | — | — |
| Errores de escritura | — | — |

Nota: al menos un registro es una parte rotada sin pie `# end`; su recuento y coste total están en el `log.log` final de esa sesión.

## Categorías

| Categoría | 13.5.2 (arranque) | 8.8.1 (arranque) |
|---|---:|---:|
| GUEST | 158 | 50 |
| HTTP | 20 | 18 |
| INPUT | 7 | 0 |
| JAVA | 4604 | 4947 |
| NATIVE | 1245 | 1415 |
| RESOURCE | 13 | 17 |
| SAVE | 47 | 36 |
| SESSION | 4 | 4 |
| STORE | 14 | 7 |
| WINDOW | 3 | 3 |
| WORLDKEYS | 2 | 0 |

## Funciones nativas (nombre lógico común)

| Nombre lógico | Offset 13.5.2 (arranque) | Offset 8.8.1 (arranque) | Llamadas 13.5.2 (arranque) | Llamadas 8.8.1 (arranque) | ms medio 13.5.2 (arranque) | ms medio 8.8.1 (arranque) |
|---|---|---|---:|---:|---:|---:|
| `Native_GameAppInitialize` | `0x21612dc` | `0x11aabc8` | 1 | 1 | 12.403 | 13.396 |
| `Native_applicationDidBecomeActive` | `0x21609b8` | `0x11abbe4` | 1 | 1 | 0.292 | 0.599 |
| `Native_applicationDidFinishLaunching` | `0x216097c` | `0x11abbd4` | 1 | 1 | 0.030 | 0.008 |
| `Native_applicationWillBecomeForeground` | `0x21609a8` | `0x11abbe0` | 1 | 1 | 1.560 | 1.185 |
| `Native_applicationWillFinishLaunching` | `0x216096c` | `0x11abaf0` | 1 | 1 | 420.456 | 1044.790 |
| `Native_createNativeApplicationLifecycleObserver` | `0x21612cc` | `0x11ab304` | 1 | 1 | 0.120 | 0.011 |
| `Native_onDrawFrame` | `0x2167bbc` | `0x11b09dc` | 1211 | 701 | 10.078 | 10.094 |
| `Native_onSurfaceChanged` | `0x2167ab0` | `0x11b08e0` | 2 | 2 | 0.527 | 0.234 |
| `Native_onSurfaceCreated` | `0x2167874` | `0x11b0844` | 1 | 1 | 7511.895 | 12941.303 |

- Solo en 13.5.2 (arranque): `Java_csdk_glucentralservices_util_AndroidPlatform_deleteConsentCallbacks`, `Java_csdk_glucentralservices_util_AndroidPlatform_onRequestCMPConsentInfoComple`, `Java_csdk_glucentralservices_util_AndroidPlatform_onShowConsentComplete`, `Java_csdk_glucentralservices_util_AndroidPlatform_onTimerEvent`, `SetCurrentNetworkStatus`
- Solo en 8.8.1 (arranque): `Native_NotifyAppRunning`, `Native_NotifyFocusChange`, `Native_NotifySurfaceChange`, `PumpMessageQueue`

## Métodos Java

- Comunes: 48 · solo 13.5.2 (arranque): 97 · solo 8.8.1 (arranque): 37
- Solo 13.5.2 (arranque) (primeros 30): `AnalyticsFactory.<init>`, `AnalyticsFactory.createAnalytics`, `AndroidPlatform.<init>`, `AndroidPlatform.checkPrivateDirectoryExists`, `AndroidPlatform.generateUUID`, `AndroidPlatform.getApplicationID`, `AndroidPlatform.getApplicationVersion`, `AndroidPlatform.getCpuCoreCount`, `AndroidPlatform.getCpuName`, `AndroidPlatform.getDeviceTier`, `AndroidPlatform.getETC2IfSupported`, `AndroidPlatform.getFromStringStore`, `AndroidPlatform.getGpuDeviceName`, `AndroidPlatform.getGpuDeviceVendor`, `AndroidPlatform.getLanguage`, `AndroidPlatform.getRamAmount`, `AndroidPlatform.getScreenSize`, `AndroidPlatform.privateFilePath`, `AndroidPlatform.readAssetAsString`, `AndroidPlatform.readProperties`, `AndroidPlatform.readSharedProperty`, `AndroidPlatform.registerApplicationEvent`, `AndroidPlatform.requestCMPConsentInfo`, `AndroidPlatform.scheduleEvent`, `AndroidPlatform.setToStringStore`, `AndroidPlatform.showConsent`, `AndroidPlatform.writeProperties`, `AndroidSurfaceView.Graphics_SetFramerate`, `Base.setupNimble`, `Boolean.booleanValue`
- Solo 8.8.1 (arranque) (primeros 30): `AndroidGameApp.Config_ConfigKeyExists`, `AndroidGameApp.Config_ConfigReadBoolean`, `AndroidGameApp.Config_ConfigReadString`, `AndroidGameApp.Config_ConfigWriteBoolean`, `AndroidGameApp.Config_ConfigWriteInteger`, `AndroidGameApp.Config_ConfigWriteString`, `AndroidGameApp.Device_GetCurrentUIOrientation`, `AndroidGameApp.Device_GetDeviceName`, `AndroidGameApp.Device_HideKeyboard`, `AndroidGameApp.Device_ShowKeyboard`, `AndroidGameApp.Diag_GetDeviceID`, `AndroidGameApp.Diag_GetHardwareModel`, `AndroidGameApp.Diag_GetMemoryAvailable`, `AndroidGameApp.Diag_GetMemoryTotal`, `AndroidGameApp.Diag_GetMemoryUsed`, `AndroidGameApp.Diag_GetOSVersion`, `AndroidGameApp.Info_SysGetCountryCodeString`, `AndroidGameApp.Info_SysGetIntentExtraDataString`, `AndroidGameApp.Info_SysGetPackageName`, `AndroidGameApp.Info_SysGetProductVersionString`, `AndroidGameApp.Info_SysGetUserCurrencyCode`, `AndroidGameApp.Info_SysGetUserLocale`, `AndroidGameApp.Resources_GetAppSupportDataFolder`, `AndroidGameApp.Resources_GetAssetFileInfo`, `AndroidGameApp.Resources_GetAssetFileSize`, `AndroidGameApp.Resources_GetCacheDataFolder`, `AndroidGameApp.Resources_GetUserDataFolder`, `AndroidGameApp.UI_DidRecieveFocus`, `AndroidGameApp.UI_ProcessEvents`, `AndroidGameApp.Util_GetUUIDString`

| Método | 13.5.2 (arranque) | 8.8.1 (arranque) |
|---|---:|---:|
| `Log.getComponent` | 225 | 1069 |
| `ILog.getThresholdLevel` | 136 | 1058 |
| `GooglePlayConnect.Play_IsConnected` | 1183 | 3 |
| `NimbleCppComponentRegistrar.getComponentId` | 69 | 69 |
| `ILog.writeWithTitle` | 88 | 11 |
| `NimbleCppComponentRegistrar.register` | 23 | 23 |
| `ClassLoader.loadClass` | 26 | 19 |
| `Persistence.getStringValue` | 21 | 13 |
| `SynergyEnvironment.getComponent` | 29 | 3 |
| `Utility.registerReceiver` | 20 | 11 |
| `ApplicationEnvironment.getComponent` | 28 | 2 |
| `BaseNativeCallback.<init>` | 19 | 10 |
| `Error.<init>` | 21 | 5 |
| `PersistenceService.getPersistenceForNimbleComponent` | 14 | 8 |
| `AndroidHttpTransaction.<init>` | 10 | 9 |
| `AndroidHttpTransaction.GetStatusCode` | 10 | 9 |
| `AndroidHttpTransaction.Release` | 10 | 9 |
| `AndroidHttpTransaction.SetTimeout` | 10 | 9 |
| `AndroidHttpTransaction.Start` | 10 | 9 |
| `AndroidNotification.createNotificationChannel` | 9 | 10 |
| `ISynergyEnvironment.isDataAvailable` | 11 | 3 |
| `IApplicationEnvironment.getParameter` | 9 | 1 |
| `Enum.ordinal` | 6 | 1 |
| `INetwork.getStatus` | 6 | 1 |
| `Network.getComponent` | 6 | 1 |

## Recursos

- Comunes: 7 · solo 13.5.2 (arranque): 2 · solo 8.8.1 (arranque): 4
- Solo 13.5.2 (arranque): `asset_disk:draper_1797016502`, `asset_disk:main.1064.com.ea.game.pvz2_row.obb`
- Solo 8.8.1 (arranque): `asset_disk:draper_1797528997`, `asset_disk:main.563.com.ea.game.pvz2_row.obb`, `asset_size_miss:MetricsCache`, `asset_size_miss:partner.xml`

## Guardados

- Comunes: 21 · solo 13.5.2 (arranque): 4 · solo 8.8.1 (arranque): 1
- Solo 13.5.2 (arranque): `open_fd_read:draper_1797016502`, `read_pp:pp.dat`, `read_state:worldkeys_state.json`, `write_state:worldkeys_state.json`
- Solo 8.8.1 (arranque): `open_fd_read:draper_1797528997`

## Tienda y World Keys

- STORE 13.5.2 (arranque): `catalog_read`=1, `market_patched`=3, `market_schedule`=9, `market_schedule_memory`=1
- STORE 8.8.1 (arranque): `market_schedule`=7
- WORLDKEYS 13.5.2 (arranque): `session_begin`=1, `state`=1
- WORLDKEYS 8.8.1 (arranque): —

## Plantillas de log del juego (GUEST normalizadas)

- Solo 13.5.2 (arranque): 60 · solo 8.8.1 (arranque): 14
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   GameStateLog: GameStateMgr::DoStateChange 10`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   GameStateLog: GameStateMgr::onEnterState_MainMenu`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 10`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 11`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 15`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 16`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 17`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 18`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 20`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 21`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 23`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 24`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 25`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 26`
  - 13.5.2 (arranque): `[guest D] PvZ2Debug:   Init table 27`
  - 8.8.1 (arranque): `[guest D] PCSP: ERROR: MarketingComponent::GetAds(): Received HTTP 408 response from server.`
  - 8.8.1 (arranque): `[guest D] PCSP: ERROR: MarketingComponent::LoadAd(): Received HTTP 408 response from server.`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: CDN:: Extracting TAR file levels_challenges.tar took 0.N milliseconds`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: CDN:: Extracting TAR file levels_joust.tar took 0.N milliseconds`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: CDN:: Extracting TAR file levels_lod.tar took 0.N milliseconds`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: CDN:: Extracting TAR file levels_rifts.tar took 0.N milliseconds`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: CDN:: Extracting TAR file main.tar took 0.N milliseconds`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: Creating Marketing Component`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: Creating Marketing Component - Completion`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: Creating Marketing Component - PvZ2 Native Driver`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: Creating Marketing Component - Third Party Drivers`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: Loading main RSB from the path /D:/PVZ2PC/apk 8.8.1/com.ea.game.pvz2_row/main.563.com.ea.game.pvz2_row.obb`
  - 8.8.1 (arranque): `[guest D] PvZ2Debug: Version: 8.8.1`
  - 8.8.1 (arranque): `[guest I] JavaBase: New com/popcap/SexyAppFramework/GooglePlayPurchaseDriver.<init>(JLjava/lang/String;)V`

## Mapa de offsets → nombre lógico

Se asigna un nombre lógico a un offset solo cuando la etiqueta NATIVE aparece en el registro.

- 13.5.2 (arranque) `0x216096c` → `Native_applicationWillFinishLaunching`
- 13.5.2 (arranque) `0x216097c` → `Native_applicationDidFinishLaunching`
- 13.5.2 (arranque) `0x21609a8` → `Native_applicationWillBecomeForeground`
- 13.5.2 (arranque) `0x21609b8` → `Native_applicationDidBecomeActive`
- 13.5.2 (arranque) `0x21612cc` → `Native_createNativeApplicationLifecycleObserver`
- 13.5.2 (arranque) `0x21612dc` → `Native_GameAppInitialize`
- 13.5.2 (arranque) `0x2167874` → `Native_onSurfaceCreated`
- 13.5.2 (arranque) `0x2167ab0` → `Native_onSurfaceChanged`
- 13.5.2 (arranque) `0x2167bbc` → `Native_onDrawFrame`
- 13.5.2 (arranque) `0x21aec5c` → `SetCurrentNetworkStatus`
- 13.5.2 (arranque) `0x22c6535` → `Java_csdk_glucentralservices_util_AndroidPlatform_onTimerEvent`
- 13.5.2 (arranque) `0x22c65c9` → `Java_csdk_glucentralservices_util_AndroidPlatform_onShowConsentComplete`
- 13.5.2 (arranque) `0x22c6681` → `Java_csdk_glucentralservices_util_AndroidPlatform_deleteConsentCallbacks`
- 13.5.2 (arranque) `0x22c6875` → `Java_csdk_glucentralservices_util_AndroidPlatform_onRequestCMPConsentInfoComple`
- 8.8.1 (arranque) `0x11aabc8` → `Native_GameAppInitialize`
- 8.8.1 (arranque) `0x11ab304` → `Native_createNativeApplicationLifecycleObserver`
- 8.8.1 (arranque) `0x11abaf0` → `Native_applicationWillFinishLaunching`
- 8.8.1 (arranque) `0x11abbd4` → `Native_applicationDidFinishLaunching`
- 8.8.1 (arranque) `0x11abbe0` → `Native_applicationWillBecomeForeground`
- 8.8.1 (arranque) `0x11abbe4` → `Native_applicationDidBecomeActive`
- 8.8.1 (arranque) `0x11abd48` → `Native_NotifyFocusChange`
- 8.8.1 (arranque) `0x11abd5c` → `Native_NotifyAppRunning`
- 8.8.1 (arranque) `0x11abd70` → `Native_NotifySurfaceChange`
- 8.8.1 (arranque) `0x11b0834` → `PumpMessageQueue`
- 8.8.1 (arranque) `0x11b0844` → `Native_onSurfaceCreated`
- 8.8.1 (arranque) `0x11b08e0` → `Native_onSurfaceChanged`
- 8.8.1 (arranque) `0x11b09dc` → `Native_onDrawFrame`
