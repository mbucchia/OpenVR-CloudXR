// MIT License
//
// Copyright(c) 2026 Matthieu Bucchianeri
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "pch.h"

#include "HandDriver.h"
#include "Tracing.h"
#include "Utilities.h"

using namespace driver;
using namespace util;
using namespace xr::math;

namespace {
    enum HandSkeletonBone {
        BoneRoot = 0,
        BoneWrist,
        BoneThumb0,
        BoneThumb1,
        BoneThumb2,
        BoneThumb3,
        BoneIndexFinger0,
        BoneIndexFinger1,
        BoneIndexFinger2,
        BoneIndexFinger3,
        BoneIndexFinger4,
        BoneMiddleFinger0,
        BoneMiddleFinger1,
        BoneMiddleFinger2,
        BoneMiddleFinger3,
        BoneMiddleFinger4,
        BoneRingFinger0,
        BoneRingFinger1,
        BoneRingFinger2,
        BoneRingFinger3,
        BoneRingFinger4,
        BonePinkyFinger0,
        BonePinkyFinger1,
        BonePinkyFinger2,
        BonePinkyFinger3,
        BonePinkyFinger4,
        BoneAux_Thumb,
        BoneAux_IndexFinger,
        BoneAux_MiddleFinger,
        BoneAux_RingFinger,
        BoneAux_PinkyFinger,

        BoneCount
    };

    enum Component {
        ComponentSkeleton,
        ComponentIndexPinch,
        ComponentGrip,
        ComponentMenu,

        ComponentCount,
    };

    class HandDriver : public IHandDriver {
      public:
        HandDriver(xr::InstanceHandle& instance,
                   xr::SessionHandle& session,
                   xr::SpaceHandle& referenceSpace,
                   vr::ETrackedControllerRole role,
                   const xr::ExtensionContext& extensions)
            : m_role(role), m_instance(instance), m_session(session), m_referenceSpace(referenceSpace),
              m_supportsDataSource(extensions.IsEnabled(XR_EXT_HAND_TRACKING_DATA_SOURCE_EXTENSION_NAME)),
              m_supportsAim(extensions.IsEnabled(XR_FB_HAND_TRACKING_AIM_EXTENSION_NAME)) {
            TraceLocalActivity(local);
            const bool isLeft = m_role == vr::TrackedControllerRole_LeftHand;
            TraceLoggingWriteStart(local, "HandDriver_Ctor", TLArg(isLeft ? "Left" : "Right", "Role"));

            m_serialNumber = m_role == vr::TrackedControllerRole_LeftHand ? "HAND_LEFT" : "HAND_RIGHT";

            m_sidePath =
                xr::StringToPath(m_instance.Get(),
                                 m_role == vr::TrackedControllerRole_LeftHand ? "/user/hand/left" : "/user/hand/right");

            TraceLoggingWriteStop(local, "HandDriver_Ctor");
        }

        ~HandDriver() {
            TraceLocalActivity(local);
            TraceLoggingWriteStart(local, "HandDriver_Dtor", TLArg(m_serialNumber.c_str(), "SerialNumber"));

            TraceLoggingWriteStop(local, "HandDriver_Dtor");
        }

        vr::EVRInitError Activate(uint32_t unObjectId) override try {
            TraceLocalActivity(local);
            const bool isLeft = m_role == vr::TrackedControllerRole_LeftHand;
            TraceLoggingWriteStart(
                local, "HandDriver_Activate", TLArg(unObjectId, "ObjectId"), TLArg(isLeft ? "Left" : "Right", "Role"));

            m_deviceIndex = unObjectId;

            const vr::PropertyContainerHandle_t container =
                vr::VRProperties()->TrackedDeviceToPropertyContainer(m_deviceIndex);

            // Fill out all the properties to use SteamLink's hand tracking profile.
            vr::VRProperties()->SetInt32Property(container, vr::Prop_ControllerRoleHint_Int32, m_role);
            vr::VRProperties()->SetStringProperty(container, vr::Prop_TrackingSystemName_String, "vrlink");

            vr::VRProperties()->SetStringProperty(container, vr::Prop_ManufacturerName_String, "Hand Tracking");
            vr::VRProperties()->SetStringProperty(
                container, vr::Prop_ControllerType_String, "svl_hand_interaction_augmented");
            vr::VRProperties()->SetStringProperty(container,
                                                  vr::Prop_ModelNumber_String,
                                                  isLeft ? "VRLink Hand Tracker (Left Hand)"
                                                         : "VRLink Hand Tracker (Right Hand)");
            vr::VRProperties()->SetStringProperty(container, vr::Prop_SerialNumber_String, GetSerialNumber());
            vr::VRProperties()->SetStringProperty(container,
                                                  vr::Prop_InputProfilePath_String,
                                                  "{vrlink}/input/svl_hand_interaction_augmented_input_profile.json");
            vr::VRProperties()->SetBoolProperty(container, vr::Prop_DeviceHasNoIMU_Bool, true);

            vr::VRProperties()->SetStringProperty(
                container, vr::Prop_RenderModelName_String, "{vrlink}/rendermodels/shuttlecock");

            vr::VRProperties()->SetInt32Property(container, vr::Prop_ControllerHandSelectionPriority_Int32, 100);

            // clang-format off
            vr::VRProperties()->SetStringProperty(container, vr::Prop_NamedIconPathDeviceOff_String, isLeft ? "{vrlink}/icons/left_handtracking_off.png" : "{vrlink}/icons/right_handtracking_off.png");
            vr::VRProperties()->SetStringProperty(container, vr::Prop_NamedIconPathDeviceSearching_String, isLeft ? "{vrlink}/icons/left_handtracking_searching.png" : "{vrlink}/icons/right_handtracking_searching.png");
            vr::VRProperties()->SetStringProperty(container, vr::Prop_NamedIconPathDeviceReady_String, isLeft ? "{vrlink}/icons/left_handtracking_ready.png" : "{vrlink}/icons/right_handtracking_ready.png");
            vr::VRProperties()->SetStringProperty(container, vr::Prop_NamedIconPathDeviceReadyAlert_String, isLeft ? "{vrlink}/icons/left_handtracking_ready_info.png" : "{vrlink}/icons/right_handtracking_ready_info.png");
            // clang-format on

            // Create all the input components.
            vr::VRDriverInput()->CreateSkeletonComponent(container,
                                                         isLeft ? "/input/skeleton/left" : "/input/skeleton/right",
                                                         isLeft ? "/skeleton/hand/left" : "/skeleton/hand/right",
                                                         "/pose/raw",
                                                         vr::VRSkeletalTracking_Full,
                                                         nullptr,
                                                         0,
                                                         &m_components[ComponentSkeleton]);
            vr::VRDriverInput()->CreateScalarComponent(container,
                                                       "/input/index_pinch/value",
                                                       &m_components[ComponentIndexPinch],
                                                       vr::VRScalarType_Absolute,
                                                       vr::VRScalarUnits_NormalizedOneSided);
            vr::VRDriverInput()->CreateScalarComponent(container,
                                                       "/input/grip/value",
                                                       &m_components[ComponentGrip],
                                                       vr::VRScalarType_Absolute,
                                                       vr::VRScalarUnits_NormalizedOneSided);
            if (isLeft) {
                vr::VRDriverInput()->CreateBooleanComponent(
                    container, "/input/system/click", &m_components[ComponentMenu]);
            }

            // Initialize the OpenXR hand joints tracker.
            {
                XrHandTrackerCreateInfoEXT createInfo = {XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT};
                createInfo.hand = isLeft ? XR_HAND_LEFT_EXT : XR_HAND_RIGHT_EXT;
                createInfo.handJointSet = XR_HAND_JOINT_SET_DEFAULT_EXT;

                // Only track actual hands, not hands derived from the motion controllers.
                const XrHandTrackingDataSourceEXT dataSource = XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_EXT;
                XrHandTrackingDataSourceInfoEXT dataSourceInfo = {XR_TYPE_HAND_TRACKING_DATA_SOURCE_INFO_EXT};
                dataSourceInfo.requestedDataSourceCount = 1;
                dataSourceInfo.requestedDataSources = const_cast<XrHandTrackingDataSourceEXT*>(&dataSource);
                if (m_supportsDataSource) {
                    createInfo.next = &dataSourceInfo;
                }

                CHECK_XRCMD(
                    xrCreateHandTrackerEXT(m_session.Get(), &createInfo, m_handTracker.Put(xrDestroyHandTrackerEXT)));
                if (isLeft) {
                    createInfo.hand = XR_HAND_RIGHT_EXT;
                    CHECK_XRCMD(xrCreateHandTrackerEXT(
                        m_session.Get(), &createInfo, m_otherHandTracker.Put(xrDestroyHandTrackerEXT)));
                }
            }

            ApplySettingsChanges();

            m_ready = true;

            TraceLoggingWriteStop(local, "HandDriver_Activate");

            return vr::VRInitError_None;
        } catch (const std::exception& ex) {
            DriverLog("Failed to activate the hand tracking device: %s", ex.what());
            return vr::VRInitError_Driver_Failed;
        }

        void Deactivate() override {
            TraceLocalActivity(local);
            TraceLoggingWriteStart(local, "HandDriver_Deactivate", TLArg(m_deviceIndex, "ObjectId"));

            m_deviceIndex = vr::k_unTrackedDeviceIndexInvalid;
            m_ready = false;

            TraceLoggingWriteStop(local, "HandDriver_Deactivate");
        }

        void EnterStandby() override {
            TraceLocalActivity(local);
            TraceLoggingWriteStart(local, "HandDriver_EnterStandby", TLArg(m_deviceIndex, "ObjectId"));

            TraceLoggingWriteStop(local, "HandDriver_EnterStandby");
        }

        void LeaveStandby() override {
            TraceLocalActivity(local);
            TraceLoggingWriteStart(local, "HandDriver_LeaveStandby", TLArg(m_deviceIndex, "ObjectId"));

            TraceLoggingWriteStop(local, "HandDriver_LeaveStandby");
        }

        void* GetComponent(const char* pchComponentNameAndVersion) override {
            return nullptr;
        }

        vr::DriverPose_t GetPose() override {
            // This method is not used by SteamVR.
            return {};
        }

        void DebugRequest(const char* pchRequest, char* pchResponseBuffer, uint32_t unResponseBufferSize) override {
            if (unResponseBufferSize >= 1) {
                pchResponseBuffer[0] = 0;
            }
        }

        std::vector<XrActionSuggestedBinding> CreateBindings(XrActionSet actionSet) override {
            TraceLocalActivity(local);
            const bool isLeft = m_role == vr::TrackedControllerRole_LeftHand;
            TraceLoggingWriteStart(local, "HandDriver_CreateBindings", TLArg(isLeft ? "Left" : "Right", "Role"));

            std::vector<XrActionSuggestedBinding> bindings;

            // Setup bindings for actions based on the OpenXR hand interaction profile. Caller must ensure that profile
            // is supported.

            // Binding for the pose. We use the aim pose.
            {
                XrActionCreateInfo actionCreateInfo = {XR_TYPE_ACTION_CREATE_INFO};
                strcpy_s(actionCreateInfo.actionName, isLeft ? "steamvr_left_hand_pose" : "steamvr_right_hand_pose");
                strcpy_s(actionCreateInfo.localizedActionName, isLeft ? "Left Hand Pose" : "Right Hand Pose");
                actionCreateInfo.actionType = XR_ACTION_TYPE_POSE_INPUT;
                actionCreateInfo.countSubactionPaths = 0;
                CHECK_XRCMD(xrCreateAction(actionSet, &actionCreateInfo, m_trackingPoseAction.Put(xrDestroyAction)));

                XrActionSpaceCreateInfo actionSpaceCreateInfo = {XR_TYPE_ACTION_SPACE_CREATE_INFO};
                actionSpaceCreateInfo.action = m_trackingPoseAction.Get();
                actionSpaceCreateInfo.subactionPath = XR_NULL_PATH;
                actionSpaceCreateInfo.poseInActionSpace = Pose::Identity();
                CHECK_XRCMD(xrCreateActionSpace(
                    m_session.Get(), &actionSpaceCreateInfo, m_trackingPoseSpace.Put(xrDestroySpace)));

                auto& binding = bindings.emplace_back();
                binding.action = m_trackingPoseAction.Get();
                binding.binding = xr::StringToPath(
                    m_instance.Get(), isLeft ? "/user/hand/left/input/aim/pose" : "/user/hand/right/input/aim/pose");
            }

            // Bindings for gestures.
            const auto addInput = [&](Component index,
                                      XrActionType actionType,
                                      const char* path,
                                      const char* id,
                                      const char* prettyName) {
                XrActionCreateInfo actionCreateInfo = {XR_TYPE_ACTION_CREATE_INFO};
                strcpy_s(actionCreateInfo.actionName,
                         xr::detail::_Fmt("steamvr_%s_%s", isLeft ? "left" : "right", id).c_str());
                strcpy_s(actionCreateInfo.localizedActionName,
                         xr::detail::_Fmt("%s Controller %s", isLeft ? "Left" : "Right", prettyName).c_str());
                actionCreateInfo.actionType = actionType;
                actionCreateInfo.countSubactionPaths = 0;
                CHECK_XRCMD(xrCreateAction(actionSet, &actionCreateInfo, m_actions[index].Put(xrDestroyAction)));

                auto& binding = bindings.emplace_back();
                binding.action = m_actions[index].Get();
                binding.binding = xr::StringToPath(
                    m_instance.Get(),
                    xr::detail::_Fmt("/user/hand/%s/input/%s", isLeft ? "left" : "right", path).c_str());
            };

            // clang-format off
            addInput(ComponentIndexPinch, XR_ACTION_TYPE_FLOAT_INPUT, "pinch_ext/value", "pinch_value", "Pinch Analog");
            addInput(ComponentGrip, XR_ACTION_TYPE_FLOAT_INPUT, "grasp_ext/value", "grasp_value", "Grasp Analog");
            // clang-format on

            TraceLoggingWriteStop(local, "HandDriver_CreateBindings");

            return bindings;
        }

        std::string GetInteractionProfile() const override {
            return "/interaction_profiles/ext/hand_interaction_ext";
        }

        void ApplySettingsChanges() override {
            TraceLocalActivity(local);
            TraceLoggingWriteStart(local,
                                   "HandDriver_ApplySettingsChanges",
                                   TLArg(m_deviceIndex, "ObjectId"),
                                   TLArg(m_role == vr::TrackedControllerRole_LeftHand ? "Left" : "Right", "Role"));

            m_useMenuGesture = vr::VRSettings()->GetBool("driver_cloudxr", "enable_tap_palm");

            TraceLoggingWriteStop(local, "HandDriver_ApplySettingsChanges");
        }

        void UpdateTrackingState(XrTime time, bool yieldToController) override {
            TraceLocalActivity(local);
            const bool isLeft = m_role == vr::TrackedControllerRole_LeftHand;
            TraceLoggingWriteStart(local,
                                   "HandDriver_UpdateTrackingState",
                                   TLArg(m_deviceIndex, "ObjectId"),
                                   TLArg(isLeft ? "Left" : "Right", "Role"),
                                   TLArg(time, "Time"),
                                   TLArg(yieldToController, "YieldToController"));

            vr::DriverPose_t pose = {};
            pose.qWorldFromDriverRotation.w = pose.qDriverFromHeadRotation.w = pose.qRotation.w = 1.0;

            m_isYieldingToController = yieldToController;
            m_isActive = false;

            if (m_ready) {
                if (m_actions[ComponentIndexPinch].Get() != XR_NULL_HANDLE) {
                    // Query hand interaction.
                    XrInteractionProfileState state = {XR_TYPE_INTERACTION_PROFILE_STATE};
                    CHECK_XRCMD(xrGetCurrentInteractionProfile(m_session.Get(), m_sidePath, &state));
                    TraceLoggingWriteTagged(
                        local,
                        "HandDriver_UpdateTrackingState",
                        TLArg(state.interactionProfile != XR_NULL_PATH
                                  ? xr::PathToString(m_instance.Get(), state.interactionProfile).c_str()
                                  : "",
                              "InteractionProfile"));

                    XrSpaceLocation location = {XR_TYPE_SPACE_LOCATION};
                    CHECK_XRCMD(xrLocateSpace(m_trackingPoseSpace.Get(), m_referenceSpace.Get(), time, &location));
                    TraceLoggingWriteTagged(local,
                                            "HandDriver_UpdateTrackingState",
                                            TLArg((int)location.locationFlags, "LocationFlags"),
                                            TLArg(xr::ToString(location.pose).c_str(), "AimPose"));

                    // TODO: CloudXR advertises this today, but doesn't actually return any data... Once they do, figure
                    // out what to do here to provide a more stable aim pose.
                }

                // Query hand joints.
                static constexpr auto k_TrackedJoint = XR_HAND_JOINT_WRIST_EXT;
                XrHandJointsLocateInfoEXT info = {XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT};
                info.baseSpace = m_referenceSpace.Get();
                info.time = time;
                XrHandJointLocationEXT joints[XR_HAND_JOINT_COUNT_EXT] = {};
                XrHandJointVelocityEXT velocities[XR_HAND_JOINT_COUNT_EXT] = {};
                XrHandJointLocationsEXT locations = {XR_TYPE_HAND_JOINT_LOCATIONS_EXT};
                XrHandJointVelocitiesEXT locationVelocities = {XR_TYPE_HAND_JOINT_VELOCITIES_EXT};
                locations.next = &locationVelocities;
                locations.jointLocations = joints;
                locations.jointCount = XR_HAND_JOINT_COUNT_EXT;
                locationVelocities.jointVelocities = velocities;
                locationVelocities.jointCount = XR_HAND_JOINT_COUNT_EXT;
                XrHandTrackingAimStateFB aimState = {XR_TYPE_HAND_TRACKING_AIM_STATE_FB};
                if (m_supportsAim) {
                    locationVelocities.next = &aimState;
                }
                CHECK_XRCMD(xrLocateHandJointsEXT(m_handTracker.Get(), &info, &locations));
                TraceLoggingWriteTagged(local,
                                        "HandDriver_UpdateTrackingState",
                                        TLArg(!!locations.isActive, "IsActive"),
                                        TLArg((int)joints[k_TrackedJoint].locationFlags, "LocationFlags"),
                                        TLArg(xr::ToString(joints[k_TrackedJoint].pose).c_str(), "TrackedJointPose"));

                // Update the root pose. When the hand yields to the controller, report it as disconnected, so that
                // SteamVR gives the hand role to the controller.
                m_isActive = locations.isActive;
                pose.deviceIsConnected = locations.isActive && !m_isYieldingToController;
                pose.result = vr::TrackingResult_Running_OutOfRange;

                pose.poseIsValid = Pose::IsPoseValid(joints[k_TrackedJoint].locationFlags);
                if (pose.poseIsValid) {
                    const auto& location = joints[k_TrackedJoint];

                    pose.vecPosition[0] = location.pose.position.x;
                    pose.vecPosition[1] = location.pose.position.y;
                    pose.vecPosition[2] = location.pose.position.z;
                    pose.qRotation.x = location.pose.orientation.x;
                    pose.qRotation.y = location.pose.orientation.y;
                    pose.qRotation.z = location.pose.orientation.z;
                    pose.qRotation.w = location.pose.orientation.w;

                    const auto velocity = velocities[k_TrackedJoint];
                    if (velocity.velocityFlags & XR_SPACE_VELOCITY_LINEAR_VALID_BIT) {
                        pose.vecVelocity[0] = velocity.linearVelocity.x;
                        pose.vecVelocity[1] = velocity.linearVelocity.y;
                        pose.vecVelocity[2] = velocity.linearVelocity.z;
                    }
                    if (velocity.velocityFlags & XR_SPACE_VELOCITY_ANGULAR_VALID_BIT) {
                        pose.vecAngularVelocity[0] = velocity.angularVelocity.x;
                        pose.vecAngularVelocity[1] = velocity.angularVelocity.y;
                        pose.vecAngularVelocity[2] = velocity.angularVelocity.z;
                    }

                    DirectX::XMVECTOR position, orientation, scale;
                    DirectX::XMMatrixDecompose(&scale, &orientation, &position, m_poseOffset);
                    pose.vecDriverFromHeadTranslation[0] = DirectX::XMVectorGetX(position);
                    pose.vecDriverFromHeadTranslation[1] = DirectX::XMVectorGetY(position);
                    pose.vecDriverFromHeadTranslation[2] = DirectX::XMVectorGetZ(position);
                    pose.qDriverFromHeadRotation.x = DirectX::XMVectorGetX(orientation);
                    pose.qDriverFromHeadRotation.y = DirectX::XMVectorGetY(orientation);
                    pose.qDriverFromHeadRotation.z = DirectX::XMVectorGetZ(orientation);
                    pose.qDriverFromHeadRotation.w = DirectX::XMVectorGetW(orientation);

                    LARGE_INTEGER nowQpc = {};
                    QueryPerformanceCounter(&nowQpc);
                    XrTime now = 0;
                    CHECK_XRCMD(xrConvertWin32PerformanceCounterToTimeKHR(m_instance.Get(), &nowQpc, &now));
                    pose.poseTimeOffset = (time - now) / 1e9;

                    if (Pose::IsPoseTracked(joints[k_TrackedJoint].locationFlags)) {
                        pose.result = vr::TrackingResult_Running_OK;
                    }
                }
                vr::VRServerDriverHost()->TrackedDevicePoseUpdated(m_deviceIndex, pose, sizeof(pose));

                // Update the skeleton.
                if (pose.poseIsValid) {
                    using namespace DirectX;

                    vr::VRBoneTransform_t transforms[BoneCount]{};

                    const auto StorePose = [&](vr::VRBoneTransform_t& bone, const XMMATRIX& pose) {
                        XMVECTOR position, orientation, scale;
                        XMMatrixDecompose(&scale, &orientation, &position, pose);

                        // Per ALVR:
                        // // Convert to SteamVR frame of reference
                        // let(orientation, position) = if id == *LEFT_HAND_ID{
                        // (
                        //    Quat::from_xyzw(-o.z, -o.y, -o.x, o.w),
                        //    Vec3::new(-p.z, -p.y, -p.x),
                        // )} else {
                        // (
                        //    Quat::from_xyzw(o.z, o.y, -o.x, o.w),
                        //    Vec3::new(p.z, p.y, -p.x),
                        // )};
                        //
                        // Also, HmdQuaternionf_t is w,x,y,z
                        if (isLeft) {
                            bone.orientation = {XMVectorGetW(orientation),
                                                -XMVectorGetZ(orientation),
                                                -XMVectorGetY(orientation),
                                                -XMVectorGetX(orientation)};
                            bone.position = {
                                -XMVectorGetZ(position), -XMVectorGetY(position), -XMVectorGetX(position), 1.f};
                        } else {
                            bone.orientation = {XMVectorGetW(orientation),
                                                XMVectorGetZ(orientation),
                                                XMVectorGetY(orientation),
                                                -XMVectorGetX(orientation)};
                            bone.position = {
                                XMVectorGetZ(position), XMVectorGetY(position), -XMVectorGetX(position), 1.f};
                        }
                    };

                    XMMATRIX openxrRootPose, openxrWristPose, openxrPreviousJointPose;
                    for (uint32_t i = 0; i < BoneCount; i++) {
                        XMMATRIX openvrPose;
                        if (i <= BonePinkyFinger4) {
                            const XMMATRIX openxrPose = LoadXrPose(joints[i].pose);

                            // Re-root the transforms according to the hierarchy at:
                            // https://github.com/ValveSoftware/openvr/wiki/Hand-Skeleton#bone-structure
                            switch (i) {
                            case BoneRoot:
                                // There is only one root bone. It is intended to not translate or rotate, so that it
                                // can be constrained to the reference pose of the controller that is animating the
                                // skeleton.
                                static_assert(k_TrackedJoint == XR_HAND_JOINT_WRIST_EXT);
                                // TODO: Magic root transform. Should try to understand why this is needed.
                                openvrPose =
                                    DirectX::XMMatrixRotationQuaternion(DirectX::XMQuaternionRotationRollPitchYaw(
                                        DEG_TO_RAD(isLeft ? -270.f : 90.f), DEG_TO_RAD(180.f), DEG_TO_RAD(0.f)));
                                openxrRootPose = openxrPose;
                                break;

                            case BoneWrist:
                                openvrPose = XMMatrixIdentity();
                                openxrWristPose = openxrPose;
                                break;

                            case BoneThumb0:
                            case BoneIndexFinger0:
                            case BoneMiddleFinger0:
                            case BoneRingFinger0:
                            case BonePinkyFinger0:
                                // Reset to the wrist base pose for each metacarpal.
                                openxrPreviousJointPose = openxrWristPose;

                                // Magic rotation for metacarpal.
                                openxrPreviousJointPose =
                                    XMMatrixMultiply(XMMatrixRotationQuaternion(XMQuaternionRotationRollPitchYaw(
                                                         DEG_TO_RAD(90.f), DEG_TO_RAD(-90.f), DEG_TO_RAD(0.f))),
                                                     openxrPreviousJointPose);

                                // Intentional fall-through.

                            default:
                                openvrPose =
                                    XMMatrixMultiply(openxrPose, XMMatrixInverse(nullptr, openxrPreviousJointPose));
                                openxrPreviousJointPose = openxrPose;
                                break;
                            }
                        } else {
                            // The skeleton has 5 auxiliary bones ('aux bones' for short) for helping in the
                            // construction of hand poses. These bones have the same position and rotation and rotation
                            // as the last knuckle bone in each finger, but are direct children of the root bone.
                            uint32_t knuckle;
                            switch (i) {
                            case BoneAux_Thumb:
                                knuckle = BoneThumb2;
                                break;
                            case BoneAux_IndexFinger:
                                knuckle = BoneIndexFinger3;
                                break;
                            case BoneAux_MiddleFinger:
                                knuckle = BoneMiddleFinger3;
                                break;
                            case BoneAux_RingFinger:
                                knuckle = BoneRingFinger3;
                                break;
                            case BoneAux_PinkyFinger:
                                knuckle = BonePinkyFinger3;
                                break;
                            }

                            const XMMATRIX openxrKnucklePose = LoadXrPose(joints[knuckle].pose);

                            openvrPose = XMMatrixMultiply(openxrKnucklePose, XMMatrixInverse(nullptr, openxrRootPose));
                        }

                        StorePose(transforms[i], openvrPose);
                    }

                    vr::VRDriverInput()->UpdateSkeletonComponent(m_components[ComponentSkeleton],
                                                                 vr::VRSkeletalMotionRange_WithController,
                                                                 transforms,
                                                                 BoneCount);
                    vr::VRDriverInput()->UpdateSkeletonComponent(m_components[ComponentSkeleton],
                                                                 vr::VRSkeletalMotionRange_WithoutController,
                                                                 transforms,
                                                                 BoneCount);
                }

                // Detect gestures. These may not be used if the hand interaction profile is active.
                if (m_isYieldingToController) {
                    ResetHandGestures();
                } else {
                    // The pinch strength from the runtime, when available.
                    std::optional<float> runtimePinch;
                    if (m_supportsAim && (aimState.status & XR_HAND_TRACKING_AIM_VALID_BIT_FB)) {
                        runtimePinch = aimState.pinchStrengthIndex;
                    }

                    XrHandJointLocationEXT otherJoints[XR_HAND_JOINT_COUNT_EXT] = {};
                    if (isLeft) {
                        locations.next = nullptr;
                        locations.jointLocations = otherJoints;
                        locations.jointCount = XR_HAND_JOINT_COUNT_EXT;
                        CHECK_XRCMD(xrLocateHandJointsEXT(m_otherHandTracker.Get(), &info, &locations));
                    }
                    ProcessHandGestures(time, joints, otherJoints, runtimePinch);
                }
            }

            TraceLoggingWriteStop(
                local, "HandDriver_UpdateTrackingState", TLArg(pose.poseTimeOffset, "PoseTimeOffset"));
        }

        void UpdateInputsState(XrTime time) {
            TraceLocalActivity(local);
            const bool isLeft = m_role == vr::TrackedControllerRole_LeftHand;
            TraceLoggingWriteStart(local,
                                   "HandDriver_UpdateInputsState",
                                   TLArg(m_deviceIndex, "ObjectId"),
                                   TLArg(isLeft ? "Left" : "Right", "Role"),
                                   TLArg(time, "Time"));

            if (m_ready && m_isYieldingToController) {
                // Release all inputs while the controller has priority.
                vr::VRDriverInput()->UpdateScalarComponent(m_components[ComponentIndexPinch], 0.f, 0.0);
                vr::VRDriverInput()->UpdateScalarComponent(m_components[ComponentGrip], 0.f, 0.0);
                if (isLeft) {
                    vr::VRDriverInput()->UpdateBooleanComponent(m_components[ComponentMenu], false, 0.0);
                }
            } else if (m_ready) {
                const auto updateAnalog = [&](Component index) {
                    if (m_actions[index].Get() == XR_NULL_HANDLE) {
                        return false;
                    }

                    XrActionStateGetInfo info = {XR_TYPE_ACTION_STATE_GET_INFO};
                    info.action = m_actions[index].Get();
                    XrActionStateFloat state = {XR_TYPE_ACTION_STATE_FLOAT};
                    CHECK_XRCMD(xrGetActionStateFloat(m_session.Get(), &info, &state));
                    TraceLoggingWriteTagged(local,
                                            "HandDriver_UpdateInputs_UpdateScalarComponent",
                                            TLArg(!!state.isActive, "IsActive"),
                                            TLArg(state.currentState, "State"));
                    if (!state.isActive) {
                        return false;
                    }

                    vr ::VRDriverInput()->UpdateScalarComponent(m_components[index], state.currentState, 0.0);
                    return true;
                };

                if (!updateAnalog(ComponentIndexPinch)) {
                    // Fallback to gesture detection based on hand joints poses.
                    vr::VRDriverInput()->UpdateScalarComponent(m_components[ComponentIndexPinch], m_indexPinch, 0.0);
                }
                updateAnalog(ComponentGrip);
                if (isLeft) {
                    vr::VRDriverInput()->UpdateBooleanComponent(m_components[ComponentMenu], m_indexPalmTouch, 0.0);
                }
            }

            TraceLoggingWriteStop(local, "HandDriver_UpdateInputsState");
        }

        vr::TrackedDeviceIndex_t GetDeviceIndex() const {
            return m_deviceIndex;
        }

        bool IsActive() const override {
            return m_isActive;
        }

        const char* GetSerialNumber() const {
            return m_serialNumber.c_str();
        }

      private:
        void ProcessHandGestures(XrTime time,
                                 XrHandJointLocationEXT (&joints)[XR_HAND_JOINT_COUNT_EXT],
                                 XrHandJointLocationEXT (&otherJoints)[XR_HAND_JOINT_COUNT_EXT],
                                 std::optional<float> runtimePinch) {
            TraceLocalActivity(local);
            const bool isLeft = m_role == vr::TrackedControllerRole_LeftHand;
            TraceLoggingWriteStart(local,
                                   "HandDriver_ProcessHandGestures",
                                   TLArg(m_deviceIndex, "ObjectId"),
                                   TLArg(isLeft ? "Left" : "Right", "Role"),
                                   TLArg(runtimePinch.value_or(-1.f), "RuntimePinch"));

            // Returns how close two joints are, from 0 (2cm or more between their surfaces) to 1 (1cm or less), or
            // nothing if they are not tracked.
            const auto jointProximity = [](const XrHandJointLocationEXT& joint1,
                                           const XrHandJointLocationEXT& joint2) -> std::optional<float> {
                static constexpr float NearDistance = 0.01f;
                static constexpr float FarDistance = 0.02f;

                if (!(Pose::IsPoseValid(joint1.locationFlags) && Pose::IsPoseValid(joint2.locationFlags))) {
                    return {};
                }

                // Compute the distance between the two joints, and subtract the radii.
                const float distance =
                    std::max(Length(joint1.pose.position - joint2.pose.position) - joint1.radius - joint2.radius, 0.f);

                return 1.f -
                       (std::clamp(distance, NearDistance, FarDistance) - NearDistance) / (FarDistance - NearDistance);
            };

            const XrDuration elapsed = m_lastGesturesTime ? std::max(time - m_lastGesturesTime, (XrDuration)0) : 0;
            m_lastGesturesTime = time;

            if (runtimePinch) {
                m_indexPinch = std::clamp(*runtimePinch, 0.f, 1.f);
            } else {
                // Estimate from the distance between the tips of the thumb and the index, then debounce.
                static constexpr XrDuration k_PinchReleaseDuration = 100'000'000; // 0.1s from 1 to 0.
                const float pinch =
                    jointProximity(joints[XR_HAND_JOINT_INDEX_TIP_EXT], joints[XR_HAND_JOINT_THUMB_TIP_EXT])
                        .value_or(0.f);
                const float maxDrop = (float)elapsed / k_PinchReleaseDuration;
                m_indexPinch = std::max(pinch, m_indexPinch - maxDrop);
            }

            if (isLeft && m_useMenuGesture) {
                // Tap the palm of one hand with the index of the other hand.
                static constexpr float k_PressThreshold = 0.75f;           // About 1.25cm.
                static constexpr float k_ReleaseThreshold = 0.25f;         // About 1.75cm.
                static constexpr XrDuration k_PressDuration = 60'000'000;  // 60ms.
                static constexpr XrDuration k_ClickDuration = 100'000'000; // 100ms.
                static constexpr XrDuration k_ClickCooldown = 500'000'000; // 0.5s.

                const auto touch1 =
                    jointProximity(joints[XR_HAND_JOINT_INDEX_TIP_EXT], otherJoints[XR_HAND_JOINT_PALM_EXT]);
                const auto touch2 =
                    jointProximity(otherJoints[XR_HAND_JOINT_INDEX_TIP_EXT], joints[XR_HAND_JOINT_PALM_EXT]);
                const bool isTouching =
                    touch1.value_or(0.f) > k_PressThreshold || touch2.value_or(0.f) > k_PressThreshold;
                const bool isReleased =
                    touch1.value_or(1.f) < k_ReleaseThreshold && touch2.value_or(1.f) < k_ReleaseThreshold;

                // Debounce.
                if (m_isPalmTapLatched) {
                    if (isReleased) {
                        m_isPalmTapLatched = false;
                    }
                } else if (isTouching) {
                    if (!m_palmTouchStartTime) {
                        m_palmTouchStartTime = time;
                    }
                    if (time - m_palmTouchStartTime >= k_PressDuration) {
                        m_isPalmTapLatched = true;
                        m_palmTouchStartTime = 0;
                        if (!m_lastPalmClickTime || time - m_lastPalmClickTime >= k_ClickCooldown) {
                            m_lastPalmClickTime = time;
                        }
                    }
                } else {
                    m_palmTouchStartTime = 0;
                }

                m_indexPalmTouch = m_lastPalmClickTime && time - m_lastPalmClickTime < k_ClickDuration;
            } else {
                // Release the button if the gesture was disabled while it was held.
                m_indexPalmTouch = false;
                m_isPalmTapLatched = false;
                m_palmTouchStartTime = 0;
            }

            TraceLoggingWriteStop(local,
                                  "HandDriver_ProcessHandGestures",
                                  TLArg(m_indexPinch, "IndexPinch"),
                                  TLArg(m_indexPalmTouch, "IndexPalmTouch"));
        }

        void ResetHandGestures() {
            m_indexPinch = 0.f;
            m_indexPalmTouch = false;
            m_isPalmTapLatched = false;
            m_palmTouchStartTime = 0;
            m_lastGesturesTime = 0;
        }

        const vr::ETrackedControllerRole m_role;
        xr::InstanceHandle& m_instance;
        xr::SessionHandle& m_session;
        xr::SpaceHandle& m_referenceSpace;

        vr::TrackedDeviceIndex_t m_deviceIndex = vr::k_unTrackedDeviceIndexInvalid;
        vr::VRInputComponentHandle_t m_components[ComponentCount] = {};

        std::string m_serialNumber;
        bool m_useMenuGesture = false;

        bool m_ready = false;

        XrPath m_sidePath = XR_NULL_PATH;
        xr::HandTrackerHandle m_handTracker;
        xr::HandTrackerHandle m_otherHandTracker;
        xr::ActionHandle m_actions[ComponentCount];
        xr::ActionHandle m_trackingPoseAction;
        xr::SpaceHandle m_trackingPoseSpace;

        float m_indexPinch = 0.f;
        bool m_indexPalmTouch = false;
        XrTime m_lastGesturesTime = 0;
        XrTime m_palmTouchStartTime = 0;
        XrTime m_lastPalmClickTime = 0;
        bool m_isPalmTapLatched = false;

        const bool m_supportsDataSource;
        const bool m_supportsAim;
        bool m_isActive = false;
        bool m_isYieldingToController = false;

        DirectX::XMMATRIX m_poseOffset = DirectX::XMMatrixIdentity();
    };
} // namespace

namespace driver {
    std::unique_ptr<IHandDriver> CreateHandDriver(xr::InstanceHandle& instance,
                                                  xr::SessionHandle& session,
                                                  xr::SpaceHandle& referenceSpace,
                                                  vr::ETrackedControllerRole role,
                                                  const xr::ExtensionContext& extensions) {
        return std::make_unique<HandDriver>(instance, session, referenceSpace, role, extensions);
    }
} // namespace driver
