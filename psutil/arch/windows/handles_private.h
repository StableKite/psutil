/* NT layouts from official psutil 9410f4328af630da3f8edd04909bc21461ca757e. */
#ifndef PSUTIL_HANDLES_PRIVATE_H
#define PSUTIL_HANDLES_PRIVATE_H
#define PSUTIL_ObjectTypesInformation 3
#define PSUTIL_ProcessHandleInformation 51
#define PSUTIL_FileBasicInformation 4
#define PSUTIL_FileStandardInformation 5
typedef struct _PSUTIL_OBJECT_TYPE_INFORMATION {
    UNICODE_STRING TypeName;
    ULONG TotalNumberOfObjects;
    ULONG TotalNumberOfHandles;
    ULONG TotalPagedPoolUsage;
    ULONG TotalNonPagedPoolUsage;
    ULONG TotalNamePoolUsage;
    ULONG TotalHandleTableUsage;
    ULONG HighWaterNumberOfObjects;
    ULONG HighWaterNumberOfHandles;
    ULONG HighWaterPagedPoolUsage;
    ULONG HighWaterNonPagedPoolUsage;
    ULONG HighWaterNamePoolUsage;
    ULONG HighWaterHandleTableUsage;
    ULONG InvalidAttributes;
    GENERIC_MAPPING GenericMapping;
    ULONG ValidAccessMask;
    BOOLEAN SecurityRequired;
    BOOLEAN MaintainHandleCount;
    UCHAR TypeIndex;  // since Windows 8.1
    CHAR ReservedByte;
    ULONG PoolType;
    ULONG DefaultPagedPoolCharge;
    ULONG DefaultNonPagedPoolCharge;
} PSUTIL_OBJECT_TYPE_INFORMATION, *PSUTIL_POBJECT_TYPE_INFORMATION;

typedef struct _PSUTIL_OBJECT_TYPES_INFORMATION {
    ULONG NumberOfTypes;
} PSUTIL_OBJECT_TYPES_INFORMATION, *PSUTIL_POBJECT_TYPES_INFORMATION;

typedef struct _PSUTIL_FILE_BASIC_INFORMATION {
    LARGE_INTEGER CreationTime;
    LARGE_INTEGER LastAccessTime;
    LARGE_INTEGER LastWriteTime;
    LARGE_INTEGER ChangeTime;
    ULONG FileAttributes;
} PSUTIL_FILE_BASIC_INFORMATION, *PSUTIL_PFILE_BASIC_INFORMATION;

typedef struct _PSUTIL_FILE_STANDARD_INFORMATION {
    LARGE_INTEGER AllocationSize;
    LARGE_INTEGER EndOfFile;
    ULONG NumberOfLinks;
    BOOLEAN DeletePending;
    BOOLEAN Directory;
} PSUTIL_FILE_STANDARD_INFORMATION, *PSUTIL_PFILE_STANDARD_INFORMATION;

typedef struct _PSUTIL_PROCESS_HANDLE_TABLE_ENTRY_INFO {
    HANDLE HandleValue;
    SIZE_T HandleCount;
    SIZE_T PointerCount;
    ACCESS_MASK GrantedAccess;
    ULONG ObjectTypeIndex;
    ULONG HandleAttributes;
    ULONG Reserved;
} PSUTIL_PROCESS_HANDLE_TABLE_ENTRY_INFO,
    *PSUTIL_PPROCESS_HANDLE_TABLE_ENTRY_INFO;

typedef struct _PSUTIL_PROCESS_HANDLE_SNAPSHOT_INFORMATION {
    ULONG_PTR NumberOfHandles;
    ULONG_PTR Reserved;
    PSUTIL_PROCESS_HANDLE_TABLE_ENTRY_INFO Handles[1];
} PSUTIL_PROCESS_HANDLE_SNAPSHOT_INFORMATION,
    *PSUTIL_PPROCESS_HANDLE_SNAPSHOT_INFORMATION;


#endif
