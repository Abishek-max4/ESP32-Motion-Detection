# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

file(MAKE_DIRECTORY
  "C:/Espressif/esp-idf/components/bootloader/subproject"
  "C:/ACME_Abi_projects/esp32_camera/crct_final_motion_det_with_server_id_upload/build/bootloader"
  "C:/ACME_Abi_projects/esp32_camera/crct_final_motion_det_with_server_id_upload/build/bootloader-prefix"
  "C:/ACME_Abi_projects/esp32_camera/crct_final_motion_det_with_server_id_upload/build/bootloader-prefix/tmp"
  "C:/ACME_Abi_projects/esp32_camera/crct_final_motion_det_with_server_id_upload/build/bootloader-prefix/src/bootloader-stamp"
  "C:/ACME_Abi_projects/esp32_camera/crct_final_motion_det_with_server_id_upload/build/bootloader-prefix/src"
  "C:/ACME_Abi_projects/esp32_camera/crct_final_motion_det_with_server_id_upload/build/bootloader-prefix/src/bootloader-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "C:/ACME_Abi_projects/esp32_camera/crct_final_motion_det_with_server_id_upload/build/bootloader-prefix/src/bootloader-stamp/${subDir}")
endforeach()
