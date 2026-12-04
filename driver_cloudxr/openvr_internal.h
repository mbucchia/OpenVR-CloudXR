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

#pragma once

// Undocumented OpenVR interfaces.

namespace vr {

    typedef uint64_t PathHandle_t;

    typedef struct PathWrite_t {
        PathHandle_t ulPath;
        enum EPropertyWriteType writeType;
        enum ETrackedPropertyError eSetError;
        void* pvBuffer; // void *
        uint32_t unBufferSize;
        PropertyTypeTag_t unTag;
        enum ETrackedPropertyError eError;
        char* pszPath; // const char *
    } PathWrite_t;

    typedef struct PathRead_t {
        PathHandle_t ulPath;
        void* pvBuffer; // void *
        uint32_t unBufferSize;
        PropertyTypeTag_t unTag;
        uint32_t unRequiredBufferSize;
        enum ETrackedPropertyError eError;
        char* pszPath; // const char *
    } PathRead_t;

    class IVRPaths {
      public:
        virtual ETrackedPropertyError ReadPathBatch(PropertyContainerHandle_t ulRootHandle,
                                                    struct PathRead_t* pBatch,
                                                    uint32_t unBatchEntryCount) = 0;
        virtual ETrackedPropertyError WritePathBatch(PropertyContainerHandle_t ulRootHandle,
                                                     struct PathWrite_t* pBatch,
                                                     uint32_t unBatchEntryCount) = 0;
        virtual ETrackedPropertyError StringToHandle(PathHandle_t* pHandle, char* pchPath) = 0;
        virtual ETrackedPropertyError HandleToString(PathHandle_t pHandle,
                                                     char* pchBuffer,
                                                     uint32_t unBufferSize,
                                                     uint32_t* punBufferSizeUsed) = 0;
    };

    inline const char* IVRPaths_Version = "IVRPaths_001";

    inline IVRPaths* VRPaths() {
        EVRInitError eError;
        return (IVRPaths*)VRDriverContext()->GetGenericInterface(IVRPaths_Version, &eError);
    }

    // Write a boolean to the global paths (root 0x600000000), which the settings schema can test with "requires_paths"
    // to hide settings that do not apply (eg: "/driver_cloudxr/service_start_supported").
    inline void VRPathsSetGlobalBool(const char* pchPath, bool value) {
        PathHandle_t pathHandle = 0;
        VRPaths()->StringToHandle(&pathHandle, (char*)pchPath);
        PathWrite_t write{};
        write.ulPath = pathHandle;
        write.writeType = PropertyWrite_Set;
        write.unTag = k_unBoolPropertyTag;
        write.unBufferSize = sizeof(value);
        write.pvBuffer = &value;
        write.pszPath = nullptr;
        VRPaths()->WritePathBatch(0x600000000, &write, 1);
    }

} // namespace vr
