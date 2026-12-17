// Copyright 2026 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <array>
#include <map>
#include <optional>
#include <memory>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

#include <jni.h>

#include "Common/CommonTypes.h"
#include "Common/TraversalClient.h"
#include "Core/Boot/Boot.h"
#include "Core/Config/NetplaySettings.h"
#include "Core/NetPlayClient.h"
#include "Core/NetPlayCommon.h"
#include "Core/NetPlayServer.h"
#include "UICommon/GameFile.h"
#include "UICommon/NetPlayIndex.h"

#include "jni/AndroidCommon/AndroidCommon.h"
#include "jni/AndroidCommon/IDCache.h"
#include "jni/NetPlay/NetPlayUICallbacks.h"

static NetPlay::NetPlayUICallbacks* GetUICallbacksPointer(JNIEnv* env, jobject obj)
{
  return reinterpret_cast<NetPlay::NetPlayUICallbacks*>(
      env->GetLongField(obj, IDCache::GetNetPlayUICallbacksPointer()));
}

static NetPlay::NetPlayClient* GetClientPointer(JNIEnv* env, jobject obj)
{
  return reinterpret_cast<NetPlay::NetPlayClient*>(
      env->GetLongField(obj, IDCache::GetNetPlayClientPointer()));
}

static NetPlay::NetPlayServer* GetServerPointer(JNIEnv* env, jobject obj)
{
  return reinterpret_cast<NetPlay::NetPlayServer*>(
      env->GetLongField(obj, IDCache::GetNetPlayServerPointer()));
}

static jintArray PadMappingArrayToJIntArray(JNIEnv* env, const NetPlay::PadMappingArray& mapping)
{
  const jsize size = static_cast<jsize>(mapping.size());
  jintArray jmapping = env->NewIntArray(size);
  std::array<jint, std::tuple_size_v<std::decay_t<decltype(mapping)>>> values;
  for (size_t i = 0; i < mapping.size(); i++)
    values[i] = static_cast<jint>(mapping[i]);
  env->SetIntArrayRegion(jmapping, 0, size, values.data());
  return jmapping;
}

static bool JIntArrayToPadMappingArray(JNIEnv* env, jintArray jmapping,
                                       NetPlay::PadMappingArray* mapping)
{
  if (env->GetArrayLength(jmapping) != static_cast<jsize>(mapping->size()))
    return false;

  std::array<jint, std::tuple_size_v<std::decay_t<decltype(*mapping)>>> values;
  env->GetIntArrayRegion(jmapping, 0, static_cast<jsize>(values.size()), values.data());
  for (size_t i = 0; i < mapping->size(); i++)
    (*mapping)[i] = static_cast<NetPlay::PlayerId>(values[i]);
  return true;
}

extern "C" {

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeSendMessage(JNIEnv* env,
                                                                                 jobject obj,
                                                                                 jstring jmessage)
{
  if (auto* client = GetClientPointer(env, obj))
    client->SendChatMessage(GetJString(env, jmessage));
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeSetHostInputAuthority(
    JNIEnv* env, jobject obj, jboolean enable)
{
  if (auto* server = GetServerPointer(env, obj))
    server->SetHostInputAuthority(static_cast<bool>(enable));
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeAdjustClientPadBufferSize(
    JNIEnv* env, jobject obj, jint buffer)
{
  if (auto* client = GetClientPointer(env, obj))
    client->AdjustPadBufferSize(static_cast<u32>(buffer));
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeAdjustServerPadBufferSize(
    JNIEnv* env, jobject obj, jint buffer)
{
  if (auto* server = GetServerPointer(env, obj))
    server->AdjustPadBufferSize(static_cast<u32>(buffer));
}

JNIEXPORT jlong JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeCreateUICallbacks(
    JNIEnv* env, jobject obj, jobjectArray jgame_files)
{
  std::vector<std::shared_ptr<const UICommon::GameFile>> games;
  const jsize count = env->GetArrayLength(jgame_files);
  games.reserve(count);
  for (jsize i = 0; i < count; i++)
  {
    jobject jgame_file = env->GetObjectArrayElement(jgame_files, i);
    auto* game_ptr = reinterpret_cast<std::shared_ptr<const UICommon::GameFile>*>(
        env->GetLongField(jgame_file, IDCache::GetGameFilePointer()));
    if (game_ptr)
      games.push_back(*game_ptr);
    env->DeleteLocalRef(jgame_file);
  }

  return reinterpret_cast<jlong>(new NetPlay::NetPlayUICallbacks(obj, std::move(games)));
}

JNIEXPORT jlong JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeJoin(JNIEnv* env, jobject obj)
{
  auto* ui = GetUICallbacksPointer(env, obj);

  const std::string traversal_host = Config::Get(Config::NETPLAY_TRAVERSAL_SERVER);
  const u16 traversal_port = Config::Get(Config::NETPLAY_TRAVERSAL_PORT);
  const std::string nickname = Config::Get(Config::NETPLAY_NICKNAME);

  std::string host_ip;
  u16 host_port;
  bool is_traversal;

  // When hosting, join our own server on localhost
  if (auto* server = GetServerPointer(env, obj))
  {
    host_ip = "127.0.0.1";
    host_port = server->GetPort();
    is_traversal = false;
  }
  else
  {
    const std::string traversal_choice = Config::Get(Config::NETPLAY_TRAVERSAL_CHOICE);
    is_traversal = traversal_choice == "traversal";
    host_ip = is_traversal ? Config::Get(Config::NETPLAY_HOST_CODE) :
                             Config::Get(Config::NETPLAY_ADDRESS);
    host_port = Config::Get(Config::NETPLAY_CONNECT_PORT);
  }

  auto client = std::make_unique<NetPlay::NetPlayClient>(
      host_ip, host_port, ui, nickname,
      NetPlay::NetTraversalConfig{is_traversal, traversal_host, traversal_port});

  if (!client->IsConnected())
    return 0;

  return reinterpret_cast<jlong>(client.release());
}

JNIEXPORT jlong JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeHost(JNIEnv* env, jobject obj)
{
  auto* ui = GetUICallbacksPointer(env, obj);

  const std::string traversal_choice = Config::Get(Config::NETPLAY_TRAVERSAL_CHOICE);
  const bool is_traversal = traversal_choice == "traversal";
  const bool use_upnp = Config::Get(Config::NETPLAY_USE_UPNP);
  const std::string traversal_host = Config::Get(Config::NETPLAY_TRAVERSAL_SERVER);
  const u16 traversal_port = Config::Get(Config::NETPLAY_TRAVERSAL_PORT);
  const u16 traversal_port_alt = Config::Get(Config::NETPLAY_TRAVERSAL_PORT_ALT);

  const u16 host_port = is_traversal ? Config::Get(Config::NETPLAY_LISTEN_PORT) :
                                       Config::Get(Config::NETPLAY_HOST_PORT);

  auto server = std::make_unique<NetPlay::NetPlayServer>(
      host_port, use_upnp, ui,
      NetPlay::NetTraversalConfig{is_traversal, traversal_host, traversal_port,
                                  traversal_port_alt});

  if (!server->is_connected)
    return 0;

  const std::string network_mode = Config::Get(Config::NETPLAY_NETWORK_MODE);
  const bool host_input_authority = network_mode == "hostinputauthority" || network_mode == "golf";
  server->SetHostInputAuthority(host_input_authority);
  server->AdjustPadBufferSize(Config::Get(Config::NETPLAY_BUFFER_SIZE));

  return reinterpret_cast<jlong>(server.release());
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeChangeGame(JNIEnv* env,
                                                                                jobject obj,
                                                                                jobject jgame_file)
{
  auto* server = GetServerPointer(env, obj);
  if (!server)
    return;

  const auto& game_file = *reinterpret_cast<std::shared_ptr<const UICommon::GameFile>*>(
      env->GetLongField(jgame_file, IDCache::GetGameFilePointer()));

  server->ChangeGame(game_file->GetSyncIdentifier(), game_file->GetLongName());
}

JNIEXPORT jboolean JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeDoAllPlayersHaveGame(
    JNIEnv* env, jobject obj)
{
  if (auto* client = GetClientPointer(env, obj))
    return static_cast<jboolean>(client->DoAllPlayersHaveGame());
  return JNI_TRUE;
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeStartGame(JNIEnv* env,
                                                                               jobject obj)
{
  auto* server = GetServerPointer(env, obj);
  if (!server)
    return;

  server->RequestStartGame();
}

JNIEXPORT jint JNICALL Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeGetPort(
    JNIEnv* env, jobject obj)
{
  if (auto* server = GetServerPointer(env, obj))
    return static_cast<jint>(server->GetPort());
  return 0;
}

JNIEXPORT jstring JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeGetExternalIpAddress(
    JNIEnv* env, jobject)
{
  std::string ip = NetPlay::GetExternalIPAddress();
  if (ip.empty())
    return nullptr;
  return ToJString(env, ip);
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeReconnectTraversal(JNIEnv*,
                                                                                        jobject)
{
  if (Common::g_TraversalClient)
    Common::g_TraversalClient->ReconnectToServer();
}

JNIEXPORT jintArray JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeGetPadMapping(JNIEnv* env,
                                                                                   jobject obj)
{
  auto* server = GetServerPointer(env, obj);
  if (!server)
    return env->NewIntArray(0);

  return PadMappingArrayToJIntArray(env, server->GetPadMapping());
}

JNIEXPORT jintArray JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeGetWiimoteMapping(JNIEnv* env,
                                                                                       jobject obj)
{
  auto* server = GetServerPointer(env, obj);
  if (!server)
    return env->NewIntArray(0);

  return PadMappingArrayToJIntArray(env, server->GetWiimoteMapping());
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeSetPadMapping(
    JNIEnv* env, jobject obj, jintArray jmapping)
{
  auto* server = GetServerPointer(env, obj);
  if (!server)
    return;

  NetPlay::PadMappingArray mapping = server->GetPadMapping();
  if (JIntArrayToPadMappingArray(env, jmapping, &mapping))
    server->SetPadMapping(mapping);
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeSetWiimoteMapping(
    JNIEnv* env, jobject obj, jintArray jmapping)
{
  auto* server = GetServerPointer(env, obj);
  if (!server)
    return;

  NetPlay::PadMappingArray mapping = server->GetWiimoteMapping();
  if (JIntArrayToPadMappingArray(env, jmapping, &mapping))
    server->SetWiimoteMapping(mapping);
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeComputeGameDigest(JNIEnv* env,
                                                                                       jobject obj)
{
  auto* server = GetServerPointer(env, obj);
  auto* ui = GetUICallbacksPointer(env, obj);
  if (!server || !ui)
    return;

  server->ComputeGameDigest(ui->GetCurrentGameIdentifier());
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeComputeSDCardDigest(
    JNIEnv* env, jobject obj)
{
  if (auto* server = GetServerPointer(env, obj))
    server->ComputeGameDigest(NetPlay::NetPlayClient::GetSDCardIdentifier());
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeAbortGameDigest(JNIEnv* env,
                                                                                     jobject obj)
{
  if (auto* server = GetServerPointer(env, obj))
    server->AbortGameDigest();
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeReleaseUICallbacks(
    JNIEnv*, jobject, jlong pointer)
{
  delete reinterpret_cast<NetPlay::NetPlayUICallbacks*>(pointer);
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeReleaseBootSessionData(
    JNIEnv*, jobject, jlong pointer)
{
  delete reinterpret_cast<BootSessionData*>(pointer);
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeReleaseClient(JNIEnv*, jobject,
                                                                                   jlong pointer)
{
  delete reinterpret_cast<NetPlay::NetPlayClient*>(pointer);
}

JNIEXPORT void JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_NetplaySession_nativeReleaseServer(JNIEnv*, jobject,
                                                                                   jlong pointer)
{
  delete reinterpret_cast<NetPlay::NetPlayServer*>(pointer);
}

}  // extern "C"

static jobject MakeBrowserListResult(JNIEnv* env, jobjectArray sessions, const std::string& error)
{
  jstring jerror = ToJString(env, error);
  jobject result =
      env->NewObject(IDCache::GetBrowserListResultClass(), IDCache::GetBrowserListResultConstructor(),
                     sessions, jerror);
  env->DeleteLocalRef(jerror);
  env->DeleteLocalRef(sessions);
  return result;
}

extern "C" {

JNIEXPORT jobject JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_model_NetplayBrowser_list(JNIEnv* env, jclass,
                                                                          jstring jname,
                                                                          jstring jregion,
                                                                          jint visibility,
                                                                          jboolean hide_in_game)
{
  std::map<std::string, std::string> filters;
  filters["version"] = "MPN";

  const std::string name = GetJString(env, jname);
  if (!name.empty())
    filters["name"] = name;

  const std::string region = GetJString(env, jregion);
  if (!region.empty())
    filters["region"] = region;

  if (visibility == 1)
    filters["password"] = "0";
  else if (visibility == 2)
    filters["password"] = "1";

  if (hide_in_game == JNI_TRUE)
    filters["in_game"] = "0";

  const jclass session_class = IDCache::GetNetplayBrowserSessionClass();
  NetPlayIndex index;
  const std::optional<std::vector<NetPlaySession>> entries = index.List(filters);
  if (!entries)
  {
    std::string error = index.GetLastError();
    if (error.empty())
      error = "Unknown error";
    return MakeBrowserListResult(env, env->NewObjectArray(0, session_class, nullptr), error);
  }

  jobjectArray sessions =
      env->NewObjectArray(static_cast<jsize>(entries->size()), session_class, nullptr);
  for (jsize i = 0; i < static_cast<jsize>(entries->size()); ++i)
  {
    const NetPlaySession& entry = (*entries)[i];
    jstring jsession_name = ToJString(env, entry.name);
    jstring jgame_id = ToJString(env, entry.game_id);
    jstring jmethod = ToJString(env, entry.method);
    jstring jserver_id = ToJString(env, entry.server_id);
    jobject session = env->NewObject(
        session_class, IDCache::GetNetplayBrowserSessionConstructor(), jsession_name, jgame_id,
        static_cast<jint>(entry.player_count), static_cast<jboolean>(entry.in_game),
        static_cast<jboolean>(entry.has_password), jmethod, jserver_id,
        static_cast<jint>(entry.port));
    env->SetObjectArrayElement(sessions, i, session);
    env->DeleteLocalRef(session);
    env->DeleteLocalRef(jsession_name);
    env->DeleteLocalRef(jgame_id);
    env->DeleteLocalRef(jmethod);
    env->DeleteLocalRef(jserver_id);
  }

  return MakeBrowserListResult(env, sessions, "");
}

JNIEXPORT jstring JNICALL
Java_org_dolphinemu_dolphinemu_features_netplay_model_NetplayBrowser_nativeDecryptServerId(
    JNIEnv* env, jclass, jstring jserver_id, jstring jpassword)
{
  NetPlaySession session;
  session.server_id = GetJString(env, jserver_id);
  const std::optional<std::string> decrypted = session.DecryptID(GetJString(env, jpassword));
  if (!decrypted)
    return nullptr;
  return ToJString(env, *decrypted);
}

}  // extern "C"
