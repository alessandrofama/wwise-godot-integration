#pragma once

#if defined(TOOLS_ENABLED)
#include <godot_cpp/classes/dir_access.hpp>
#endif

#include "AK/SoundEngine/Common/AkCallbackTypes.h"
#include "AK/SoundEngine/Common/AkTypes.h"
#include "core/wwise_logger.h"
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <limits>

using namespace godot;

const float INVALID_RTPC_VALUE = 1.0f;
const unsigned int AK_MAX_ENVIRONMENTS = 4;
constexpr uint64_t INVALID_ROOM_ID = std::numeric_limits<uint64_t>::max();
const AkGameObjectID OUTDOORS_ROOM_ID = (AkGameObjectID)-4;

struct AkEventCallbackPackage
{
	uint64_t object_id{};
	Callable* cookie{};
	bool notify_end_of_event{};
};

enum SamplesPerFrame
{
	SAMPLES_256 = 0,
	SAMPLES_512,
	SAMPLES_1024,
	SAMPLES_2048
};

enum NumRefillsInVoice
{
	REFILLS_2 = 0,
	REFILLS_4
};

enum SampleRate
{
	RATE_16000 = 0,
	RATE_24000,
	RATE_32000,
	RATE_44100,
	RATE_48000
};

enum class AkSpatialPlane2D
{
	XY,
	XZ
};

static const char* wwise_error_string(AKRESULT errcode)
{
	switch (errcode)
	{
		case AK_NotImplemented:
			return "AK_NotImplemented";
		case AK_Success:
			return "AK_Success";
		case AK_Fail:
			return "AK_Fail";
		case AK_PartialSuccess:
			return "AK_PartialSuccess";
		case AK_NotCompatible:
			return "AK_NotCompatible";
		case AK_AlreadyConnected:
			return "AK_AlreadyConnected";
		case AK_InvalidFile:
			return "AK_InvalidFile";
		case AK_AudioFileHeaderTooLarge:
			return "AK_AudioFileHeaderTooLarge";
		case AK_MaxReached:
			return "AK_MaxReached";
		case AK_InvalidID:
			return "AK_InvalidID";
		case AK_IDNotFound:
			return "AK_IDNotFound";
		case AK_InvalidInstanceID:
			return "AK_InvalidInstanceID";
		case AK_NoMoreData:
			return "AK_NoMoreData";
		case AK_InvalidStateGroup:
			return "AK_InvalidStateGroup";
		case AK_ChildAlreadyHasAParent:
			return "AK_ChildAlreadyHasAParent";
		case AK_InvalidLanguage:
			return "AK_InvalidLanguage";
		case AK_CannotAddItselfAsAChild:
			return "AK_CannotAddItselfAsAChild";
		case AK_InvalidParameter:
			return "AK_InvalidParameter";
		case AK_ElementAlreadyInList:
			return "AK_ElementAlreadyInList";
		case AK_PathNotFound:
			return "AK_PathNotFound";
		case AK_PathNoVertices:
			return "AK_PathNoVertices";
		case AK_PathNotRunning:
			return "AK_PathNotRunning";
		case AK_PathNotPaused:
			return "AK_PathNotPaused";
		case AK_PathNodeAlreadyInList:
			return "AK_PathNodeAlreadyInList";
		case AK_PathNodeNotInList:
			return "AK_PathNodeNotInList";
		case AK_DataNeeded:
			return "AK_DataNeeded";
		case AK_NoDataNeeded:
			return "AK_NoDataNeeded";
		case AK_DataReady:
			return "AK_DataReady";
		case AK_NoDataReady:
			return "AK_NoDataReady";
		case AK_InsufficientMemory:
			return "AK_InsufficientMemory";
		case AK_Cancelled:
			return "AK_Cancelled";
		case AK_UnknownBankID:
			return "AK_UnknownBankID";
		case AK_BankReadError:
			return "AK_BankReadError";
		case AK_InvalidSwitchType:
			return "AK_InvalidSwitchType";
		case AK_FormatNotReady:
			return "AK_FormatNotReady";
		case AK_WrongBankVersion:
			return "AK_WrongBankVersion";
		case AK_FileNotFound:
			return "AK_FileNotFound";
		case AK_DeviceNotReady:
			return "AK_DeviceNotReady";
		case AK_BankAlreadyLoaded:
			return "AK_BankAlreadyLoaded";
		case AK_RenderedFX:
			return "AK_RenderedFX";
		case AK_ProcessNeeded:
			return "AK_ProcessNeeded";
		case AK_ProcessDone:
			return "AK_ProcessDone";
		case AK_MemManagerNotInitialized:
			return "AK_MemManagerNotInitialized";
		case AK_StreamMgrNotInitialized:
			return "AK_StreamMgrNotInitialized";
		case AK_SSEInstructionsNotSupported:
			return "AK_SSEInstructionsNotSupported";
		case AK_Busy:
			return "AK_Busy";
		case AK_UnsupportedChannelConfig:
			return "AK_UnsupportedChannelConfig";
		case AK_PluginMediaNotAvailable:
			return "AK_PluginMediaNotAvailable";
		case AK_MustBeVirtualized:
			return "AK_MustBeVirtualized";
		case AK_CommandTooLarge:
			return "AK_CommandTooLarge";
		case AK_RejectedByFilter:
			return "AK_RejectedByFilter";
		case AK_InvalidCustomPlatformName:
			return "AK_InvalidCustomPlatformName";
		case AK_DLLCannotLoad:
			return "AK_DLLCannotLoad";
		case AK_DLLPathNotFound:
			return "AK_DLLPathNotFound";
		case AK_NoJavaVM:
			return "AK_NoJavaVM";
		case AK_OpenSLError:
			return "AK_OpenSLError";
		case AK_PluginNotRegistered:
			return "AK_PluginNotRegistered";
		case AK_DataAlignmentError:
			return "AK_DataAlignmentError";
		case AK_DeviceNotCompatible:
			return "AK_DeviceNotCompatible";
		case AK_DuplicateUniqueID:
			return "AK_DuplicateUniqueID";
		case AK_InitBankNotLoaded:
			return "AK_InitBankNotLoaded";
		case AK_DeviceNotFound:
			return "AK_DeviceNotFound";
		case AK_PlayingIDNotFound:
			return "AK_PlayingIDNotFound";
		case AK_InvalidFloatValue:
			return "AK_InvalidFloatValue";
		case AK_FileFormatMismatch:
			return "AK_FileFormatMismatch";
		case AK_NoDistinctListener:
			return "AK_NoDistinctListener";
		case AK_ResourceInUse:
			return "AK_ResourceInUse";
		case AK_InvalidBankType:
			return "AK_InvalidBankType";
		case AK_AlreadyInitialized:
			return "AK_AlreadyInitialized";
		case AK_NotInitialized:
			return "AK_NotInitialized";
		case AK_FilePermissionError:
			return "AK_FilePermissionError";
		case AK_UnknownFileError:
			return "AK_UnknownFileError";
		case AK_TooManyConcurrentOperations:
			return "AK_TooManyConcurrentOperations";
		case AK_InvalidFileSize:
			return "AK_InvalidFileSize";
		case AK_Deferred:
			return "AK_Deferred";
		case AK_FilePathTooLong:
			return "AK_FilePathTooLong";
		case AK_InvalidState:
			return "AK_InvalidState";
		default:
			return "Unknown Error";
	}
}

static bool check_error(
		const AKRESULT result, const char* function, const char* file, const int line, const String& message = "")
{
	if (result != AK_Success)
	{
		String error_message =
				vformat("[%s]: %s in %s:%d. %s", wwise_error_string(result), function, file, line, message);
		WwiseLogger::error(error_message);
		return false;
	}

	return true;
}

#define ERROR_CHECK(result) check_error(result, __FUNCTION__, __FILE__, __LINE__)
#define ERROR_CHECK_MSG(result, message) check_error(result, __FUNCTION__, __FILE__, __LINE__, message)

static inline bool should_return_if_editor() { return Engine::get_singleton()->is_editor_hint(); }

#define RETURN_IF_EDITOR                                                                                               \
	if (should_return_if_editor())                                                                                     \
	return

#define ADD_ALL_AK_EVENT_SIGNALS                                                                                       \
	ADD_SIGNAL(MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_END_OF_EVENT],  \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(MethodInfo(AkUtils::get_singleton()                                                                     \
								  ->event_callback_signals[AkUtils::AkCallbackType::AK_END_OF_DYNAMIC_SEQUENCE_ITEM],  \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MARKER],        \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_DURATION],      \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(MethodInfo(                                                                                             \
			AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_SPEAKER_VOLUME_MATRIX],       \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_STARVATION],    \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(MethodInfo(                                                                                             \
			AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MUSIC_PLAYLIST_SELECT],       \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(MethodInfo(                                                                                             \
			AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MUSIC_PLAY_STARTED],          \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(                                                                                                        \
			MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MUSIC_SYNC_BEAT],  \
					PropertyInfo(Variant::DICTIONARY, "data")));                                                       \
	ADD_SIGNAL(                                                                                                        \
			MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MUSIC_SYNC_BAR],   \
					PropertyInfo(Variant::DICTIONARY, "data")));                                                       \
	ADD_SIGNAL(                                                                                                        \
			MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MUSIC_SYNC_ENTRY], \
					PropertyInfo(Variant::DICTIONARY, "data")));                                                       \
	ADD_SIGNAL(                                                                                                        \
			MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MUSIC_SYNC_EXIT],  \
					PropertyInfo(Variant::DICTIONARY, "data")));                                                       \
	ADD_SIGNAL(                                                                                                        \
			MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MUSIC_SYNC_GRID],  \
					PropertyInfo(Variant::DICTIONARY, "data")));                                                       \
	ADD_SIGNAL(MethodInfo(                                                                                             \
			AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MUSIC_SYNC_USER_CUE],         \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(                                                                                                        \
			MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MUSIC_SYNC_POINT], \
					PropertyInfo(Variant::DICTIONARY, "data")));                                                       \
	ADD_SIGNAL(                                                                                                        \
			MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MUSIC_SYNC_ALL],   \
					PropertyInfo(Variant::DICTIONARY, "data")));                                                       \
	ADD_SIGNAL(MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_MIDI_EVENT],    \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(MethodInfo(AkUtils::get_singleton()->event_callback_signals[AkUtils::AkCallbackType::AK_CALLBACK_BITS], \
			PropertyInfo(Variant::DICTIONARY, "data")));                                                               \
	ADD_SIGNAL(                                                                                                        \
			MethodInfo(AkUtils::get_singleton()                                                                        \
							   ->event_callback_signals[AkUtils::AkCallbackType::AK_ENABLE_GET_MUSIC_PLAY_POSITION],   \
					PropertyInfo(Variant::DICTIONARY, "data")));                                                       \
	ADD_SIGNAL(MethodInfo(                                                                                             \
			AkUtils::get_singleton()                                                                                   \
					->event_callback_signals[AkUtils::AkCallbackType::AK_ENABLE_GET_SOURCE_STREAM_BUFFERING],          \
			PropertyInfo(Variant::DICTIONARY, "data")))

static inline AkVector64 godot_to_ak_position(const Vector3& in_vec)
{
	return { (AkReal64)in_vec.x, (AkReal64)in_vec.y, (AkReal64)(in_vec.z * -1.0) };
}

static inline AkVector godot_to_ak_orientation(const Vector3& in_vec)
{
	return { (AkReal32)in_vec.x, (AkReal32)in_vec.y, (AkReal32)(in_vec.z * -1.0f) };
}

static inline void godot_transform3d_to_ak_sound_position(const Transform3D& transform, AkSoundPosition& out_sound_pos)
{
	const Vector3 pos = transform.get_origin();
	const Vector3 fwd = -transform.get_basis().get_column(2).normalized();
	const Vector3 up = transform.get_basis().get_column(1).normalized();

	out_sound_pos.Set(godot_to_ak_position(pos), godot_to_ak_orientation(fwd), godot_to_ak_orientation(up));
}

static inline void godot_transform2d_to_ak_sound_position(
		const Transform2D& transform, const real_t plane_offset, const AkSpatialPlane2D plane,
		AkSoundPosition& out_sound_pos)
{
	const Vector2 origin = transform.get_origin();
	const Vector2 y_basis =
			transform.columns[1].length_squared() <= CMP_EPSILON2 ? Vector2(0, 1) : transform.columns[1].normalized();

	const bool use_xz_plane = plane == AkSpatialPlane2D::XZ;
	const AkVector64 ak_position = use_xz_plane
			? AkVector64{ (AkReal64)origin.x, (AkReal64)plane_offset, (AkReal64)-origin.y }
			: AkVector64{ (AkReal64)origin.x, (AkReal64)-origin.y, (AkReal64)-plane_offset };
	const AkVector ak_forward =
			use_xz_plane ? AkVector{ (AkReal32)-y_basis.x, 0.0f, (AkReal32)y_basis.y } : AkVector{ 0.0f, 0.0f, 1.0f };
	const AkVector ak_up =
			use_xz_plane ? AkVector{ 0.0f, 1.0f, 0.0f } : AkVector{ (AkReal32)-y_basis.x, (AkReal32)y_basis.y, 0.0f };

	out_sound_pos.Set(ak_position, ak_forward, ak_up);
}

static inline bool find_matching_vertex(Vector3 vertex, Dictionary vert_dict, int64_t& out_idx)
{
	if (vert_dict.has(vertex))
	{
		out_idx = vert_dict[vertex];
		return true;
	}
	else
	{
		return false;
	}
}

static inline AkGameObjectID get_ak_game_object_id(const Node* p_node)
{
	return p_node == nullptr ? AK_INVALID_GAME_OBJECT : p_node->get_instance_id();
}

static void pack_base_event_info(Dictionary& r_dict, const AkEventCallbackInfo* in_pEventInfo)
{
	if (!in_pEventInfo)
		return;
	r_dict["gameObjID"] = in_pEventInfo->gameObjID;
	r_dict["playingID"] = in_pEventInfo->playingID;
	r_dict["eventID"] = in_pEventInfo->eventID;
}

static void pack_segment_info(Dictionary& r_dict, const AkSegmentInfo& in_segmentInfo)
{
	Dictionary segment_info;
	segment_info["iCurrentPosition"] = in_segmentInfo.iCurrentPosition;
	segment_info["iPreEntryDuration"] = in_segmentInfo.iPreEntryDuration;
	segment_info["iActiveDuration"] = in_segmentInfo.iActiveDuration;
	segment_info["iPostExitDuration"] = in_segmentInfo.iPostExitDuration;
	segment_info["iRemainingLookAheadTime"] = in_segmentInfo.iRemainingLookAheadTime;
	segment_info["fBeatDuration"] = in_segmentInfo.fBeatDuration;
	segment_info["fBarDuration"] = in_segmentInfo.fBarDuration;
	segment_info["fGridDuration"] = in_segmentInfo.fGridDuration;
	segment_info["fGridOffset"] = in_segmentInfo.fGridOffset;
	r_dict["segmentInfo"] = segment_info;
}

#if defined(TOOLS_ENABLED)
static bool make_dir_recursive(const String& p_directory)
{
	if (!DirAccess::dir_exists_absolute(p_directory))
	{
		auto error = DirAccess::make_dir_recursive_absolute(p_directory);
		if (error != OK)
			return false;
	}
	return true;
}

static PackedStringArray skip(const PackedStringArray& folders, int64_t n)
{
	if (n >= folders.size())
	{
		return PackedStringArray();
	}

	PackedStringArray result;
	for (int64_t i = n; i < folders.size(); i++)
	{
		result.push_back(folders[i]);
	}
	return result;
}

static PackedStringArray take(const PackedStringArray& folders, int64_t n)
{
	PackedStringArray result;
	const int64_t count = n < folders.size() ? n : folders.size();
	for (int64_t i = 0; i < count; i++)
	{
		result.push_back(folders[i]);
	}
	return result;
}
#endif
