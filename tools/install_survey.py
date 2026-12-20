"""Interactive, unprivileged installation of the Blade EFI tests."""
import hashlib,json,os,shutil,stat,subprocess,tempfile
from pathlib import Path
from datetime import datetime,timezone

PROJECT=Path(__file__).resolve().parents[1]
BUILT=PROJECT/'build/EFI/BOOT/BOOTX64.EFI'
EXPECTED='2ebad33adaa501b0c6df4e6ece27eebe5bbcf2958b020c5bf5a0720d01190eb0'
SOURCE=PROJECT/'private/confirmed-surveys'/EXPECTED/'BOOTX64.EFI'
STAGING='4fbef0472cabcb29729c79631e3bc0e50e5f63f5187b3967fb3ba5f178d737b3'
STAGE_SOURCE=PROJECT/'private/confirmed-surveys'/STAGING/'BOOTX64.EFI'
MAPPING='5378b55d4d9a03f746cc2e73c2b175f80894da04b5c9c88ba0e1215abde8b7f2'
MAP_SOURCE=PROJECT/'private/confirmed-surveys'/MAPPING/'BOOTX64.EFI'
PCI='c488096a21752f7637526546b9a2455793c63bb2a55abfc9e71b685b37464bd1'
PCI_SOURCE=PROJECT/'private/confirmed-surveys'/PCI/'BOOTX64.EFI'
RESERVE='f9a4d36b9f11334391ee0f0bed59b5864a063ea7ccd2df4b2e4fa133c4d0f72a'
RESERVE_SOURCE=PROJECT/'private/confirmed-surveys'/RESERVE/'BOOTX64.EFI'
ISOLATE='123b8eb17f714a7ca2fdbb2b7bf7e327da6d43142a18eda48219f49f23ec6af0'
ISOLATE_SOURCE=PROJECT/'private/confirmed-surveys'/ISOLATE/'BOOTX64.EFI'
MICRON='f6e66d63f55b2e5d9875067b2d04316c47b61c3cf4a6eb443b55de5aa6abed29'
MICRON_CHECK='41e3828a19a24c93192155471c28339e386e45ed16d760f37bd7b102620e3ead'
MICRON_CHECK_SOURCE=PROJECT/'private/confirmed-surveys'/MICRON_CHECK/'BOOTX64.EFI'
MICRON_ENTRY='45d61cb0215a6384673f53b72793eec64810401082516ea8e6a7467bba436e6f'
MICRON_COLLECTION='bfb6ec32ee617512bfad5f00b7b6d68655d1d8645745bb14167c5497b34b3503'
# Second kernel (19 December): reached PCI setup on the Blade, then waited for a clock.
NVRAM_CHECK='ed9ecdc5c28e4d32476abb928068073a27f922bdb74d3953fd324af32904d23d'
NVRAM_ENTRY='db64ce406f3e8b5a04b251d574c20cac7ae0f056ec8df52b7af9e4e89430f482'
NVRAM_COLLECTION='e9bc1d2d999b0225705f7ff256fe83aaca98ef951ec29d6908e47767133b772d'
# Third kernel (19 December): clock works on the Blade, the Micron volume never appeared.
CLOCK_CHECK='60edad285844e5552949b82e13763cd7498c638d05a31ec7f2b4dee0646ad606'
CLOCK_ENTRY='09a0981b617efa3de1faf6095d4d26c94b182d0bb35253f33b1c4f40c6e86640'
CLOCK_COLLECTION='fe700bfa97ef09a1aa75b5e66da351ff12435c8e9ab601dc417874cedd802f8b'
# Fourth kernel (19 December): its USB report showed both controllers powered off with no ports.
REPORT_CHECK='e015ce0235c1980d8d40d025f6c36407ac7c10af18fb74d98841e06b5478008e'
REPORT_ENTRY='8979574a13aca4ecc3bbf1491493137af4ce56a17605bc89024a16730d3fbcad'
REPORT_COLLECTION='101448f337e7f6f7b2236ddf2f5ce21fb1616f7efe275fb12046e572bfd2c5b8'
# Fifth kernel (19 December): USB and the Micron work, but the boot volume was never announced.
PORTS_CHECK='76a367001173e8e31469f616e42a66f501f497cee668fe6659e2a578b3eaea85'
PORTS_ENTRY='06ae511dd63fd2c2f03a654c6b870b4998677c54d4c2b7881447c36aeb5e9dce'
PORTS_COLLECTION='1fa8213c915473c03a3f973a5b63ffff2375acc40f1c38b4fb9772b61d24f048'
# Sixth kernel (19 December), waits for the volume itself: mounted the system read-only on the Blade.
MOUNT_CHECK='ad13ba86aa1dd3b5ac904f8db998a0deffa0737b7f0e51ffc26eaa1527c1b2a7'
MOUNT_ENTRY='de980ad9a3a19da85df6ac947972c0439ce6c9cf47bfab9693765aa2ad786a55'
MOUNT_COLLECTION='dc10f637603ce3b394091d6b0138b4916cc8cfa5d4c432e48620336b66d689c0'
# Seventh kernel (20 December): first with the desktop drivers. Two of them waited for an Apple SMC: no volume.
SMC_CHECK='9935e4921ebd6b7e5ffceb60c2d563c3000bf17c44061fe32123acd3ad4ed1e5'
SMC_ENTRY='a6516a3e87839f2ed89b64d8761491d190e09f6094b011e12833e14f3a58d9f6'
SMC_COLLECTION='784af2085597b4312fb1bf964a7ffd28b44ab4b595c44522140bccc4830750e2'
# Eighth kernel (20 December): those drivers no longer see the embedded controller. LOGIN SCREEN on the Blade, no input.
LOGIN_CHECK='9f13d5612a1034152fd73fbe3cb3c73d436cb50e32befe6d9f0a7e2f9ed1adc2'
LOGIN_ENTRY='88fbf2b0990b73b299fefb2516b70eb50ab7b38f476777ddcd24ce30dc2e7324'
LOGIN_COLLECTION='7c6564a1e9607b6befe2963722dfeefed58863fd2fa846fcfde1e28329be3a30'
# Ninth kernel (20 December): the kernel's own keyboard and mouse drivers instead of DriverKit's.
INPUT_CHECK='afd57b76f676d7a112ef5b3f244205aa7dd56323c589f8842a1dc3ce0c4a3cfe'
INPUT_ENTRY='3be6040b9c3ca97253380eb82bcae6c4bd75b5752c526a1cd9e7952bf3fd54ac'
INPUT_COLLECTION='b2ff3860d3cf1ec37a67a084887668e8a0c7f9b9e41c4a0b936a50b955c7c8c7'
# Tenth kernel (20 December): plain USB storage mode for the Micron; under UAS it kept resetting. KEYBOARD WORKS on the Blade.
PLAIN_CHECK='4d8f92f6bbe1b154b1acfe8f0eea4aca7d2aefcf94442914f4e14a8166ddb4dc'
PLAIN_ENTRY='1813f2be744359d7e4b804d542b5f30bd52692e1b2d255eda6448bc1b1a6409e'
PLAIN_COLLECTION='d1a5a6f270ed69b215f3d6cb8bae5beb091a382550439175b1b44599b2c29618'
# Eleventh kernel (20 December): the owner's VoodooI2C trackpad drivers and Apple's trackpad driver. Login screen
# reached on the Blade, trackpad dead.
VOODOO_CHECK='20559514a6d7257a988f530791a5b0e0ea967a1c9d42b662a8f3d19c517e34b7'
VOODOO_ENTRY='dfd25d7c216988d97518479ab93e33ac73a7fcf878e169ff32de66fecd1a8ea2'
VOODOO_COLLECTION='834f3d9669c92eddeca793002b5432c890cd651eafd9498853b8ab15ecad50d5'
# Twelfth kernel (20 December): the same drivers, and an on-screen report of how far they came.
PAD_CHECK='a330325315ce16108a1752c67223ebfdf81a627a66a21f97345e8dc4a8d862ad'
PAD_ENTRY='362cc5a5d6b6ffb2f48ddd2929df4b79af3548d696a3bdbb01e1d759a2350323'
PAD_COLLECTION='e46355e5537ef687beba69e908c6e5b6014cd60fdedba31197d6e15c97fb550e'
# Thirteenth kernel (20 December): the firmware lists the trackpad, and USB port 10 (the owner's mouse) exists.
# Stopped before the login screen: a rule named AppleActuatorDriver, which was not in it.
POINTER_CHECK='60c3b1927db9ad46ae05cc3411e62197e9d1d5b96d91f837d8a4aa0a6f266a99'
POINTER_ENTRY='8e8dc7493f8d66685bb71838cbfbb1c638a812ca089421a1aec67def3242e47d'
POINTER_COLLECTION='5d99596aa0762f917ab8cb7546a5639cd2b5b8603742a02243df67768262931c'
# Fourteenth kernel (20 December): AppleActuatorDriver added, and no rule names a missing driver. MOUSE WORKS on the Blade.
MOUSE_CHECK='1fb925de4ca02436349a0db48032d889bceda649494c459788999e914e8f690d'
MOUSE_ENTRY='8a5ef2c3531be48a9738fc52c27cb6c8ebf86684e534fcdc31f08a4f97a11f27'
MOUSE_COLLECTION='7cea736419e7509b048bfa728b12825550cddc1909af970e6628b9a3e6347548'
# Fifteenth kernel (20 December): makes the owner's account (tools/set_account.py); no report if the trackpad is up.
ACCOUNT_CHECK='c20464dd3f82ca6f641e979573c54acf086256e8ff51c8202430dfcd6b974513'
ACCOUNT_ENTRY='da86609533cd20b61dee55f877661d9fafc6f783ec47cc53f9ba0e1a92eba261'
ACCOUNT_COLLECTION='12eb7e7755784e497a180cc01adc007bf88d5658464a2546db5d8fecadfeeb68'
# Sixteenth kernel (20 December): the fifteenth stopped at the Apple logo, before the login screen. Sets kern.bootuuid,
# without which AppSSODaemon dies at each request, and keeps a boot log on the Micron (tools/read_log.py). DESKTOP REACHED on the Blade.
HOME_CHECK='d50b2e7bd87053096eb3320c01d6ef3681c3c162ddb9a3a1492e7644bc211ff4'
HOME_ENTRY='37ed76595713775a5229e717c7e78224c6599be4d8eb9d60b329ccb9a6ec243e'
HOME_COLLECTION='d3ab8033beb2e7da2522b231d484b80a101fff751d970d7f13a227a51567b429'
# Seventeenth kernel (20 December): the same, and a first test of the Intel graphics after login (rootprobe/gpu_test.inc).
GPU_CHECK='c44522470b0d190c07fdb1b4e4c5d398bb6eda5364bd634a61be6ee2929e8f29'
GPU_ENTRY='9769148dfb879eb43c4a53e90c7e3cad465a742dd2708eb3e5d2fa817b2d91ad'
GPU_COLLECTION='0a34bc1cd5152443d2b985ec19696429bc898275634b51c6e367bab5818ebf0a'
# Eighteenth kernel (20 December): scrolling no longer aborts apps; GPU test with page tables and the real screen.
SCROLL_CHECK='3634d8b018cd01e49f7df488b34e2f86a938854df35f7dc280ad9b6d28ca7c30'
SCROLL_ENTRY='30f031487410cae75e379215e5a9ab94313c5d5f24ce2a68d9df0ae53ae361e0'
SCROLL_COLLECTION='a127ccdf6c2b414df07659c5cc2471f9bf6f396e76138a5698000c9a1dec6edb'
# Nineteenth kernel (20 December): shutdown and restart (rootprobe/darwin27/power_off.inc); GPU test at full clock.
SHUTDOWN_CHECK='943016f78adda6bcb49e1d8f7b533498a4faa5898c5e7fd3956555423b36bd49'
SHUTDOWN_ENTRY='e8b06688ff4e4b46d11fd2f8d5c86e46f50cd1a50d8d728e6c5a81dc8f516f79'
SHUTDOWN_COLLECTION='acec56eff7c2aeda3d6969c16b6ca2a53fb57c68b089b411285364df9f0462f4'
# Twentieth kernel (20 December): no GPU test (the one before froze minutes after it), a heartbeat in the boot log.
BEAT_CHECK='68aa0fa225e126a5152cd3305ba3dbdc70963026a7ed8d06eb8c85b2d99895ce'
BEAT_ENTRY='038991359ca3d45b2c681a91311f30b6be48aeab0053ed0d0d866a48f2a98455'
BEAT_COLLECTION='2aef6ceebf1ad57ef8848ee8573bd10f5f70bd58c96ab5f28fd9622630497e34'
# Twenty-first kernel: BladeGPU, the service Mesa's Intel driver talks to, with Mesa and gpu-check carried along.
MESA_CHECK='1091b94992a0b0dceb3200d53c20d03ee415e52ce93bb0184f7d047274752ec4'
MESA_ENTRY='abfc7bff72a1779c5699dbf54359c99c29d0bbc02ebe00131b1c2a090b272d5a'
MESA_COLLECTION='ddff65f321beb44ac6ed872367c56e85858ae2c3595544fd6925b8366b8a182d'
# Twenty-second kernel: Mesa no longer calls its own open() for ever, and keeps one mapping for each object.
VULKAN_CHECK='2ebc239f0b870d72e35955761fbbb7d8773d7dba6775cb552d3ed66b5b747bf2'
VULKAN_ENTRY='165a475895c9f5f17403559f0d07f152966d78a6ff24b4036efb8d836cf2368d'
VULKAN_COLLECTION='389d30bf15becae4c0ec7e72c0b03a2b93a6a42173ada1be181a3d8ff89fb2ee'
# Twenty-third kernel: Mesa passed on the GPU; a Metal service and plugin (BladeMetal), offered after gpu-check passes.
METAL_CHECK='03af9ba4ee43d40c15d2fa4468b72509f7969996b1f5825a89c2d436e29d3e4a'
METAL_ENTRY='982ba0ce528eff557db0b1605db70b838d25891ad5888e72c2f364e92a0dcda1'
METAL_COLLECTION='f13254a5af37d2826390f0867278e438b3cb342a21c030c4b42f5b2c080313c8'
# Twenty-fourth kernel: Metal passed off screen; the display pipe and the panel, so WindowServer draws with the GPU, with a way back to software.
PIPE_CHECK='3bf1ad5742b58ca0e43ca2626da2a7fa7f7afc466e847743fb31dba04e168bfa'
PIPE_ENTRY='5480d37daf86577be6fee6c30f9e2d6cd08a862e46700dc696fbd8d6ca4126bd'
PIPE_COLLECTION='6007ccc4eddc5291e1adb69aec393df2dc9a98a7ad018a2d88a1ce8799472782'
# Twenty-fifth kernel: WindowServer could not open the GPU, as Mesa wanted a file in /tmp; now plain memory.
DESK_CHECK='feed269d12b8a461f366d514612704dea12e475547a6756c51e2500bbfc6da03'
DESK_ENTRY='67d65a0cd35deffb92c787a6142100050ba198bd8a9b9d4dc83491795c6851d1'
DESK_COLLECTION='a84c5a837a22fe7f933db06075d7bf89043d0606d5479acb8f3fe69917b5e247'
# Twenty-sixth kernel: the desktop is drawn by the GPU; its clock now goes to 1000 MHz while there is work.
CURSOR_CHECK='7b1b37829624471379179f5ce4274bc420532e04f4241f9254f68fe771876ef6'
CURSOR_ENTRY='f281abbf01227a5ea728d7ffbac81a2f5bae95b80b0383af96a3ba097f02910a'
CURSOR_COLLECTION='b82acc59422bcd1b12758df2a8a2119009bef7103d7bf5cd90b2642db4e2272d'
# Twenty-seventh kernel: the pointer is drawn by the screen's chip and the desktop is paced at 120 Hz.
FAST_CHECK='c83f2f471ae65ac2ebf432583ca5e43b3369c21debd37083308f487c1cba622d'
FAST_ENTRY='6eab69756911302a4e6eb96a2d1fe6546e56a1a5d2bc300ca2857c2154ae897d'
FAST_COLLECTION='0646ced827e6e91b6cad109494c0f5076d77526302c3de16ffffd78fb750d62a'
# Twenty-eighth kernel: as the one before, paced at the panel's own 240 Hz.
FLIP_CHECK='eaca3ef4540a42e50d1c2a01a5e439b798cd4b6326fdf46c737db56f793bb711'
FLIP_ENTRY='b6b726ad4fab8b5be7c2a529b9bb75975febf1b77fbe0860e54225750b91c733'
FLIP_COLLECTION='da083ab07088625889ce95551a6607e2e21b4416790fc5d4d651ab93c9d63331'
# Twenty-ninth kernel: whole pictures only (page flips), no HALT typing (3 seconds, any key cancels), WindowServer watched.
COLOR_CHECK='08b5bc6d71ec4bda93f9fa1010b63fbc706e5958241fe17b91ecf21f8c86a20b'
COLOR_ENTRY='8212e36d3a9ef3019f284a532d972001ab8515a43bda6f0a9f7ef1773508428e'
COLOR_COLLECTION='b2120787fc1ca0fccb83e6d17d95cfe216b87672de9663667944743a47731071'
# page flips, no HALT typing, WindowServer profile; dragging still flickered (20 December)
STEPS_CHECK='aab0040f7b105b3cb0da60166929064914f2e64f15199bd59163c65d8dc777ab'
STEPS_ENTRY='4c45f5bf78bba9b5d43b1d4a91611330602697188ac35bdaf3e89ed5ab8c1fd7'
STEPS_COLLECTION='378fb80359dbd9719b372310b7cc9cf60980a53ab4a81367cf70c32c14d7f97e'
# linearization flag, colour tables logged; extra colour pass still there (20 December)
GIVEN_CHECK='863bebaad7529d540315596b34402a2436ccd3f54c1b316b3788e8236b07efb6'
GIVEN_ENTRY='0fde732f1b71cfe3c41ab5bc3947f627d991166a651077ee9edebd0d9188acf1'
GIVEN_COLLECTION='7787bed1f71df888137f50d230e124501a69cdd1aeb2019eb0bfc95603006dea'
# first version that gives the colour steps back; staged, never installed (20 December)
LAYER_CHECK='67486c9ad158f18e98f252d8b3380da7337079da315c95e6e0d8e8cdde5a31cc'
LAYER_ENTRY='86aa3b5c1431bae65292419dccaf185baea97f5d70b9805d639d5aced289c0a1'
LAYER_COLLECTION='67ef37dd65da6bccc017e9d17e378cd059e2b4d58b4def58698a6b298b783a7b'
# gave stuck steps back to the display, but no step was stuck: the linearization entry named no plane and was dropped
SIDE_CHECK='ce368e36b9a4412ab4181fbb4c767b1d8314995bce6f8c4640ecab9c3d2d271e'
SIDE_ENTRY='6b7d9a2c909ec96fe7016564a8da90f47e1f0e301cc2f221bbc8a1c40124465d'
SIDE_COLLECTION='d482c0d115e0cff6493bac42e46b1a7b8558eb698ddf312ac301d8c84b763605'
# The desktop before drawing shaders with video pictures were allowed, with the profiler and Settings' messages on (6b7d9a2c: no extra screen pass, dragging without glitches)
CHECKED_CHECK='b8928afc315505db63d2d196b842973a890ff9a7f8740bcf2647370b8cdf2342'
CHECKED_ENTRY='fc3c5f06b3741448b4727dd642f373b4f9010662c1eb4b46d8e401e48c6fcbe1'
CHECKED_COLLECTION='5da78cbdc83b1106fedd88d5e68d7e968ebff1baf423348b3d1e828a819c7581'
# 16 MB shader thread stacks, larger drawing shaders, lighter start options (fc3c5f06)
WIRELESS_CHECK='cfebdc7300bfddde272fc0a79cc57a1b4650a2aeaa2853d43030dcf261ee62a2'
WIRELESS_ENTRY='ab4e1d6df6b1acd8079c95b40f57cc910a026db59368e7ffd660e8051c090bce'
WIRELESS_COLLECTION='9caac5ff4b7c616b382f3549c0f695644f11cf952f5c7a2e5f7cdadc56196775'
# first Wi-Fi and Bluetooth drivers, the scan and BlueTool failed (ab4e1d6d)
HEARD_CHECK='f12e1cc8710326a785503ec2022e1a5b904880ed140008404c914838baf154bd'
HEARD_ENTRY='7d36db6e62ac35599fda6b3f5bb3b52ea2e0da44213c87aa883e3363ee676afb'
HEARD_COLLECTION='7504318929ebe5ce574cf62e4d09b2592408f795305abd10613cf0424cb42f85'
# driver messages in the log, scans ran but macOS 27 could not collect the results (7d36db6e)
JOIN_CHECK='05b71ff56edcdf7e93af02b01ba371145f3294d7ea49c72d9ca1c205007ac693'
JOIN_ENTRY='ddbd051dbcb4942b898d165dd3248dcc3c39357e224a8378f4429cc85d2f8e2a'
JOIN_COLLECTION='4df9267f03f881ce8a650310d44fa7c569bb22dff8d27a3b8121dfc135ce63b0'
# networks listed, joining waits without end (ddbd051d)
ABSENT_CHECK='e6b1d4a655a111f798d3fa0f003ebe2f2d3ea68236fc800f387a6c7fee6db973'
ABSENT_ENTRY='7e7843a46e6082afd3900b7d0c8fe123c4ac24fbfb8f93d76d053da5661a78dd'
ABSENT_COLLECTION='c3b70dbec7da81d3beebf6e7fdff7e9b1a9cc0060015d56143bcebaa1a8be2b7'
# diagnosis version, join waits for EAPOLController (7e7843a4)
LAYOUT_CHECK='3d204ceef3f1b07f095130869b0c4d4383aabdad012d9c8008c494fce16f31ba'
LAYOUT_ENTRY='f9958bff423000144275d4e50f89ad0ae6cee76c64ee8fce837b3a8e37e121b9'
LAYOUT_COLLECTION='a446594106316a5b9c7c1e3264991cab6b6f87978fdb0abbda25bb90574d4206'
# EAPOLController answered, join record refused (f9958bff)
ERIC_CHECK='972b4908659057bcc294449f942c479313fcd6b58eb87bf02be231c631a8e6f2'
ERIC_ENTRY='90d20d32ff310d92480509242ce51f13004f517965a05c8efa961433d6065dab'
ERIC_COLLECTION='cfa40694b330e1c5a8be2364d228c846cb6e64a414a5610180772aa689181f3f'
# join record converted, stick's AirportItlwm 06f86dbf (90d20d32)
ALLOW_CHECK='4339228c6d477e954b8aa8bf3b6872008b6a7a021b4fd3d651ef502269e5eccb'
ALLOW_ENTRY='4e8852599f33c670b0007ebdb268e28051e40bf07e3b550c9791ff88dbab09a3'
ALLOW_COLLECTION='3bd48b252efe8ad3483fe61b15a841c63987adfe9bead324702ec5dcf83edb37'
# new driver + join conversion, WPA3 found no candidate (4e885259)
LIGHT_CHECK='606d0f2a8979a35e2c24d645546fd1b2c61eb26a9a2e68342a8b21400fff6ecc'
LIGHT_ENTRY='e6f32b2d565325a58d81a592b9821143ccc3afd68867c9e595f5c5e8d776fe5b'
LIGHT_COLLECTION='3a9f5f63925ccfa33cd441c649f8c1e91bee793a29d7c0247dd6818539d3eff8'
# WI-FI WORKS (owner confirmed), WPA3 (e6f32b2d)
KERNEL_CHECK='0bd90e0f2f6f092dc1db5e8647a759c7985d7772e6cd700c7a03d88994f9d9d6'
KERNEL_ENTRY='a986a24b0731cc3c6a34bac28bd7eff098495fade0f310fb94104f255b394f2c'
KERNEL_COLLECTION='5bf9b9ed16ba75127806dcb23ef9f26ab19f76688397b914369cb1409629a4a7'
PREVIOUS={STAGING:(EXPECTED,MAPPING),MAPPING:(STAGING,PCI),PCI:(MAPPING,RESERVE),RESERVE:(PCI,ISOLATE),
          ISOLATE:(RESERVE,MICRON),MICRON:(ISOLATE,MICRON_ENTRY),
          MICRON_ENTRY:(MICRON_CHECK,),MICRON_CHECK:(MICRON,MICRON_ENTRY),
          KERNEL_ENTRY:(MICRON_CHECK,MICRON_ENTRY,NVRAM_CHECK,NVRAM_ENTRY,
                        CLOCK_CHECK,CLOCK_ENTRY,REPORT_CHECK,REPORT_ENTRY,PORTS_CHECK,PORTS_ENTRY,
                        MOUNT_CHECK,MOUNT_ENTRY,SMC_CHECK,SMC_ENTRY,
                        LOGIN_CHECK,LOGIN_ENTRY,INPUT_CHECK,INPUT_ENTRY,PLAIN_CHECK,PLAIN_ENTRY,VOODOO_CHECK,VOODOO_ENTRY,PAD_CHECK,PAD_ENTRY,POINTER_CHECK,POINTER_ENTRY,MOUSE_CHECK,MOUSE_ENTRY,ACCOUNT_CHECK,ACCOUNT_ENTRY,HOME_CHECK,HOME_ENTRY,GPU_CHECK,GPU_ENTRY,SCROLL_CHECK,SCROLL_ENTRY,SHUTDOWN_CHECK,SHUTDOWN_ENTRY,BEAT_CHECK,BEAT_ENTRY,MESA_CHECK,MESA_ENTRY,VULKAN_CHECK,VULKAN_ENTRY,METAL_CHECK,METAL_ENTRY,PIPE_CHECK,PIPE_ENTRY,DESK_CHECK,DESK_ENTRY,CURSOR_CHECK,CURSOR_ENTRY,FAST_CHECK,FAST_ENTRY,FLIP_CHECK,FLIP_ENTRY,COLOR_CHECK,COLOR_ENTRY,STEPS_CHECK,STEPS_ENTRY,GIVEN_CHECK,GIVEN_ENTRY,LAYER_CHECK,LAYER_ENTRY,SIDE_CHECK,SIDE_ENTRY,CHECKED_CHECK,CHECKED_ENTRY,WIRELESS_CHECK,WIRELESS_ENTRY,HEARD_CHECK,HEARD_ENTRY,JOIN_CHECK,JOIN_ENTRY,ABSENT_CHECK,ABSENT_ENTRY,LAYOUT_CHECK,LAYOUT_ENTRY,ERIC_CHECK,ERIC_ENTRY,ALLOW_CHECK,ALLOW_ENTRY,LIGHT_CHECK,LIGHT_ENTRY,KERNEL_CHECK),KERNEL_CHECK:(KERNEL_ENTRY,)}
IDENTITY='8d9da266ac9af7c37cc0d20beda7c8671f28add4d9ca882e3903ca3589480377'
ESP='c12a7328-f81f-11d2-ba4b-00a0c93ec93b'

def require(condition,reason):
    if not condition:raise RuntimeError(reason)

def digest(data):
    return hashlib.sha256(data).hexdigest()

def stage():
    blob=BUILT.read_bytes()
    require(digest(blob)==EXPECTED,'Build differs from approved diagnostic. Previous copy preserved.')
    SOURCE.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
    if SOURCE.exists() and SOURCE.read_bytes()==blob:return
    with tempfile.NamedTemporaryFile(dir=SOURCE.parent,delete=False) as tmp:
        tmp.write(blob)
    os.replace(tmp.name,SOURCE)
    require(SOURCE.read_bytes()==blob,'Staged diagnostic verification failed.')

def command(*args):
    return subprocess.check_output(args,text=True,stderr=subprocess.STDOUT).strip()

def validate(disk,part):
    require(disk['type']=='disk' and disk['tran']=='usb' and disk['size']==512110190592
            and disk['model'].strip()=='400_MTFDKBK5' and not disk['ro'],
            'Expected the external 512 GB Micron. No changes made.')
    require(part['type']=='part' and part['pkname']==disk['name'] and not part['ro']
            and part['size']==1073741824 and part['label']=='BLADEEFI' and part['fstype']=='vfat'
            and (part['parttype'] or '').lower()==ESP and not part.get('children'),
            'The BLADEEFI partition layout differs from the expected 1 GiB EFI partition.')

def identify(*,require_system=False):
    links=Path('/dev/disk/by-id')
    hits=[p for p in links.glob('usb-*') if digest(os.fsencode(p.name))==IDENTITY]
    require(len(hits)==1,'Connect the original 512 GB Micron USB drive and try again.')
    link=hits[0]
    partlink=link.with_name(link.name+'-part1')
    device=link.resolve(strict=True)
    node=partlink.resolve(strict=True)
    require(device.is_block_device() and node.is_block_device(),'Expected USB block devices.')
    rows=json.loads(command('/usr/bin/lsblk','-Jb','-o',
        'NAME,PKNAME,TYPE,SIZE,MODEL,TRAN,LABEL,FSTYPE,PARTTYPE,PARTUUID,RO,MOUNTPOINTS',str(device)))['blockdevices']
    require(len(rows)==1 and rows[0]['name']==device.name,'Unexpected disk identity.')
    disk=rows[0]
    parts=disk.get('children',[])
    # Partition 2 may only be the planned macOS system partition (docs/micron-plan.md).
    if require_system:
        require(len(parts)==2,'The verified Micron APFS partition is required.')
    if len(parts)==2:
        extra=parts[1]
        require((extra.get('partuuid') or '').upper()==SYSTEM_PARTUUID and
                (extra.get('parttype') or '').upper()==SYSTEM_TYPE and not any(extra['mountpoints'] or []),
                'Unexpected partition layout.')
        if require_system:
            sysfs=Path('/sys/class/block')/extra['name']
            require(extra['type']=='part' and extra['pkname']==disk['name']
                    and (sysfs/'partition').read_text().strip()=='2'
                    and int((sysfs/'start').read_text())==2099200
                    and extra['size']==107162370048 and not list((sysfs/'holders').iterdir()),
                    'The Micron APFS partition differs from the verified layout.')
        parts=parts[:1]
    require(len(parts)==1 and parts[0]['name']==node.name,'Unexpected partition layout.')
    part=parts[0]
    validate(disk,part)
    for p in (device,node):
        require(not list((Path('/sys/class/block')/p.name/'holders').iterdir()),'Drive is in use by a storage mapping.')
    mounts=[Path(m) for m in part['mountpoints'] if m]
    require(len(mounts)<=1,'Multiple mount points found.')
    if not mounts:return partlink,None
    root=mounts[0]
    require(root.is_absolute() and root.resolve()==root and root.is_mount()
            and root.stat().st_dev==node.stat().st_rdev and root not in (Path('/'),Path('/boot'),Path('/efi'),Path('/boot/efi'))
            and str(root).startswith(('/run/media/','/media/','/mnt/')),
            'Mount the Micron through your file manager and try again.')
    return partlink,root

def snapshot(root):
    files={}
    for p in root.rglob('*'):
        info=p.lstat()
        require(info.st_dev==root.stat().st_dev and (stat.S_ISDIR(info.st_mode) or stat.S_ISREG(info.st_mode)),
                'Unexpected link or nested filesystem in the EFI folder.')
        value=None
        if stat.S_ISREG(info.st_mode):
            with p.open('rb') as f:value=hashlib.file_digest(f,'sha256').hexdigest()
        files[p.relative_to(root)]=value
    return files

def deploy(root,backup_dir,blob,recheck,expected=EXPECTED,prior=EXPECTED):
    require(expected in (EXPECTED,*PREVIOUS) and digest(blob)==expected,'Diagnostic checksum mismatch.')
    efi=root/'EFI'
    dest=efi/'BOOT/BOOTX64.EFI'
    require(not any(p.is_symlink() for p in (efi,dest.parent,dest)),'Unexpected link in EFI path.')
    if dest.is_file() and dest.read_bytes()==blob:return 'The verified diagnostic is already installed.'
    backup=None
    if efi.exists():
        before=snapshot(efi)
        backup_dir.mkdir(mode=0o700,parents=True,exist_ok=True)
        backup=Path(tempfile.mkdtemp(prefix='BLADEEFI-',dir=backup_dir))/'EFI'
        shutil.copytree(efi,backup,copy_function=shutil.copyfile)
        require(snapshot(backup)==before==snapshot(efi),'Backup verification failed. Copy cancelled.')
    recheck()
    dest.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=dest.parent,delete=False,prefix='survey-',suffix='.tmp') as f:
        tmp=Path(f.name)
        f.write(blob)
        f.flush()
        os.fsync(f.fileno())
    try:
        require(tmp.read_bytes()==blob,'Temporary file verification failed.')
        recheck()
        if expected in PREVIOUS:
            allowed=PREVIOUS[expected]
            require(prior in allowed,'Unexpected prior diagnostic.')
            require(backup and before.get(Path('BOOT/BOOTX64.EFI'))==prior
                    and digest(dest.read_bytes())==prior,'Working survey changed. Copy cancelled.')
        os.replace(tmp,dest)
        require(dest.read_bytes()==blob,'Readback failed. Check your local backup before booting.')
    finally:
        tmp.unlink(missing_ok=True)
    recheck()
    require(dest.read_bytes()==blob,'Final verification failed.')
    try:
        backup_dir.mkdir(mode=0o700,parents=True,exist_ok=True)
        receipt=backup.parent if backup else Path(tempfile.mkdtemp(prefix='BLADEEFI-',dir=backup_dir))
        (receipt/'verified.json').write_text(json.dumps(dict(
            utc=datetime.now(timezone.utc).isoformat(),sha256=expected,size=len(blob),
            previous=before.get(Path('BOOT/BOOTX64.EFI')) if backup else None)))
    except OSError:
        return 'Diagnostic installed and verified. Could not save the local receipt.'
    return 'Diagnostic installed and verified.'+(
        '\n\nPrevious EFI folder saved at '+str(backup) if backup else '')

PARTUUID='3dcbf6d9-fd02-45c8-9f52-99fc6b4a60b4'
SYSTEM_PARTUUID='150DABFE-BF74-4F1D-895B-19031510D09E'
SYSTEM_TYPE='7C3457EF-0000-11AA-AA11-00306543ECAC'
SIZE=1073741824

def fingerprint(link):
    node=link.resolve(strict=True)
    require(Path('/dev/disk/by-partuuid',PARTUUID).resolve(strict=True)==node,
            'BLADEEFI partition identity changed.')
    parent=Path('/sys/class/block',node.name).resolve(strict=True).parent
    return node,node.stat().st_rdev,(parent/'diskseq').read_text().strip()

def save_image(src,path,size):
    h=hashlib.sha256()
    with path.open('xb') as out:
        left=size
        while left:
            chunk=src.read(min(left,4*1024*1024))
            require(chunk,'Incomplete partition read. Repair cancelled.')
            h.update(chunk)
            out.write(chunk)
            left-=len(chunk)
        require(not src.read(1),'Unexpected partition length.')
        out.flush()
        os.fsync(out.fileno())
    with path.open('rb') as f:
        require(hashlib.file_digest(f,'sha256').digest()==h.digest(),'Backup verification failed.')
    path.with_suffix('.sha256').write_text(h.hexdigest()+'  '+path.name+'\n')

def repair(link,root,dialog):
    from gi.repository import Gio,GLib
    original=fingerprint(link)
    node,rdev,_=original
    target='512 GB Micron USB • serial ending 006D • '+str(node)+'\nBLADEEFI • 1 GiB FAT32 • partition 1'
    if not dialog(target+'\n\nClose file manager windows using the drive. Unmount and save a full local partition image before checking it. This may take a minute. No repair yet.',True,'Back up and check'):return
    require(identify()==(link,root) and fingerprint(link)==original,'Drive changed.')
    if root is not None:command('/usr/bin/udisksctl','unmount','-b',str(link))
    def guard():
        require(identify()==(link,None) and fingerprint(link)==original,'Drive changed or remounted. Stopping.')
    bus=Gio.bus_get_sync(Gio.BusType.SYSTEM,None)
    service='org.freedesktop.UDisks2'
    obj='/org/freedesktop/UDisks2/block_devices/'+node.name
    def filesystem(action):
        guard()
        result=bus.call_sync(service,obj,service+'.Filesystem',action,GLib.Variant('(a{sv})',({},)),
                             GLib.VariantType.new('(b)'),Gio.DBusCallFlags.NONE,300000,None)
        return result.unpack()[0]
    folder=PROJECT/'private/efi-backups'
    folder.mkdir(mode=0o700,parents=True,exist_ok=True)
    require(shutil.disk_usage(folder).free>SIZE*2,'Free at least 2 GiB locally before backing up.')
    image=Path(tempfile.mkdtemp(prefix='raw-',dir=folder))/'BLADEEFI.img'
    guard()
    args=GLib.Variant('(sa{sv})',('r',{'flags':GLib.Variant('i',os.O_EXCL)}))
    result,fds=bus.call_with_unix_fd_list_sync(service,obj,service+'.Block','OpenDevice',args,
        GLib.VariantType.new('(h)'),Gio.DBusCallFlags.NONE,120000,None,None)
    with os.fdopen(fds.get(result.unpack()[0]),'rb',buffering=0) as src:
        del fds
        require(os.fstat(src.fileno()).st_rdev==rdev,'Backup device mismatch.')
        guard()
        save_image(src,image,SIZE)
    report=subprocess.run(['/usr/bin/fsck.fat','-n',str(image)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    image.with_suffix('.log').write_bytes(report.stdout)
    require(report.returncode in (0,1),'Could not check the backup. Repair cancelled.')
    if filesystem('Check'):
        require(report.returncode==0,'Checks disagree. Leave the SSD unmounted.')
        dialog('The partition passed both checks. Reopen Install Blade EFI Diagnostic.')
        return
    if not dialog(target+'\n\nFAT errors detected. The last visible file was EFI/BOOT/BOOTX64.EFI. Repair may truncate or remove damaged files. No formatting or partition changes.\n\nVerified backup for recovery by restoring this partition image (includes the original errors)\n'+str(image)+'\n\nRepair only this partition?',True,'Repair BLADEEFI'):return
    require(filesystem('Repair'),'Repair failed. Leave the drive unmounted.')
    require(filesystem('Check'),'Errors remain. Leave the drive unmounted.')
    guard()
    image.with_suffix('.checked').write_text('UDisks repair and consistency check passed.\n')
    dialog('BLADEEFI repaired and checked. Reopen Install Blade EFI Diagnostic to install the 30-second test.')

def install_staging(link,root,dialog,mapping=False,pci=False,reserve=False,isolate=False,check=False):
    original=fingerprint(link)
    target='512 GB Micron USB • serial ending 006D • '+str(original[0])+'\nBLADEEFI • 1 GiB FAT32 • partition 1'
    names={EXPECTED:'30-second diagnostic',STAGING:'XNU RAM test',MAPPING:'XNU mapping test',PCI:'PCI device check',
           RESERVE:'collection memory test',ISOLATE:'isolation rehearsal',MICRON:'system partition check',
           MICRON_CHECK:'30-second system partition check'}
    expected=MICRON_CHECK if check else ISOLATE if isolate else RESERVE if reserve else PCI if pci else MAPPING if mapping else STAGING
    label=names[expected]
    blob={STAGING:STAGE_SOURCE,MAPPING:MAP_SOURCE,PCI:PCI_SOURCE,RESERVE:RESERVE_SOURCE,
          ISOLATE:ISOLATE_SOURCE,MICRON_CHECK:MICRON_CHECK_SOURCE}[expected].read_bytes()
    require(digest(blob)==expected,'Diagnostic checksum mismatch.')
    if not dialog(target+'\n\nClose windows using this drive. Mount if needed and check the current EFI file. Installation requires separate confirmation.',True,'Check SSD'):return
    def guard(expected_root):
        require(identify()==(link,expected_root) and fingerprint(link)==original,'Device or mount changed.')
    guard(root)
    if root is None:
        command('/usr/bin/udisksctl','mount','-b',str(link))
        _,root=identify()
    require(root is not None,'Mount unavailable.')
    guard(root)
    require(not os.statvfs(root).f_flag & os.ST_RDONLY,'Read-only volume. Stop and check the filesystem.')
    dest=root/'EFI/BOOT/BOOTX64.EFI'
    require(dest.is_file() and 0<dest.stat().st_size<=32*1024*1024,
            'Unexpected current EFI. Installation cancelled.')
    current=digest(dest.read_bytes())
    require(current in names,'Unrecognized EFI. Installation cancelled.')
    require(current==expected or current in PREVIOUS[expected],
            'Unexpected diagnostic for this step. Current EFI is the '+names[current]+'.')
    if current!=expected:
        undo={EXPECTED:'Install Blade EFI Diagnostic',STAGING:'Install Blade XNU RAM Test',
              MAPPING:'Install Blade XNU Mapping Test',PCI:'Install Blade PCI Check',
              RESERVE:'Install Blade Memory Test',ISOLATE:'Install Blade Isolation Test',
              MICRON:'the saved EFI backup'}[current]
        details={STAGING:'Copy XNU into RAM, verify it and release the buffer.',
                 MAPPING:'Check EFI code and stack mappings and release the XNU buffer.',
                 PCI:'Repeat the mapping test and read PCI controller status without changing it.',
                 RESERVE:'List firmware memory from 1 MiB to 0x4756000, claim it, verify a RAM pattern and release it.',
                 ISOLATE:'Detach the firmware drivers of the Arch NVMe, PCH USB, I2C and boot USB, turn off their bus mastering and that of the NVMe root port, check, then restore all of them. The keyboard stops for a moment during the test.',
                 MICRON_CHECK:'Check the macOS partition and the driver bundle, then keep the result on screen for 30 seconds.'}[expected]
        if not dialog(target+'\n\nCurrent EFI: '+names[current]+'. Back up the EFI folder locally and replace only EFI/BOOT/BOOTX64.EFI with the '+label+'. Restore with '+undo+'.\n\n'+details+' No kernel execution, partition changes or reboot.',True,'Back up and install '+label):return
        def recheck():guard(root)
        guard(root)
        require(digest(dest.read_bytes())==current,'Original diagnostic changed.')
        result=deploy(root,PROJECT/'private/efi-backups',blob,recheck,expected,current)
    else:result=label+' already installed and verified.'
    guard(root)
    command('/usr/bin/udisksctl','unmount','-b',str(link))
    guard(None)
    capture='whole screen' if check else 'full screen including PCI snapshot' if pci else 'full screen including the memory list' if reserve else 'full screen including both bus master lists' if isolate else 'PASS or FAIL line'
    dialog(result+'\n\nBLADEEFI unmounted. At your next planned F12 boot, select the Micron SSD. Photograph the '+capture+' before the 30-second timer expires.')

def replace_collection(target,data,recheck):
    """Swap FLAT.BIN by rename, so the drive always holds one complete bundle."""
    recheck()
    with tempfile.NamedTemporaryFile(dir=target.parent,delete=False,prefix='flat-',suffix='.tmp') as f:
        tmp=Path(f.name)
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    try:
        require(tmp.read_bytes()==data,'Bundle copy verification failed.')
        recheck()
        os.replace(tmp,target)
    finally:
        tmp.unlink(missing_ok=True)
    folder=os.open(target.parent,os.O_RDONLY)
    try:os.fsync(folder)
    finally:os.close(folder)
    recheck()
    require(target.read_bytes()==data,'Bundle readback failed.')

def desktop_installed(root):
    files=(root/'EFI/BOOT/BOOTX64.EFI',root/'EFI/BLADE27/FLAT.BIN') if root else ()
    return bool(files) and all(p.is_file() for p in files) and \
        [digest(p.read_bytes()) for p in files]==[KERNEL_ENTRY,KERNEL_COLLECTION]

def install_micron_entry(link,root,dialog):
    """Install the current kernel (loader and bundle), or switch back to its partition check.

    The loader verifies the bundle checksum before it runs anything, so a copy
    interrupted between the two files can only stop and return to firmware.
    """
    original=fingerprint(link)

    def guard(mount):
        require(identify(require_system=True)==(link,mount) and fingerprint(link)==original,
                'The Micron disk or mount changed. Installation cancelled.')

    if root is None:
        if not dialog('Mount the 1 GiB BLADEEFI partition on the 512 GB Micron to check its current EFI.',
                      True,'Mount BLADEEFI'):return
        guard(None)
        command('/usr/bin/udisksctl','mount','-b',str(link))
        _,root=identify(require_system=True)
    require(root is not None,'BLADEEFI mount unavailable.')
    guard(root)
    require(not os.statvfs(root).f_flag & os.ST_RDONLY,'BLADEEFI is mounted read-only.')
    dest=root/'EFI/BOOT/BOOTX64.EFI'
    flat=root/'EFI/BLADE27/FLAT.BIN'
    require(not any(p.is_symlink() for p in (root/'EFI',dest.parent,dest,flat.parent,flat))
            and dest.is_file() and 0<dest.stat().st_size<=32*1024*1024,'Unexpected current EFI.')
    require(flat.is_file() and 0<flat.stat().st_size<=256*1024*1024,'The Micron driver bundle is missing.')
    current=digest(dest.read_bytes())
    require(current in (*PREVIOUS[KERNEL_ENTRY],KERNEL_ENTRY),
            'Expected the partition check or the APFS entry EFI.')
    bundle=digest(flat.read_bytes())
    require(bundle in (MICRON_COLLECTION,NVRAM_COLLECTION,CLOCK_COLLECTION,REPORT_COLLECTION,PORTS_COLLECTION,
                       MOUNT_COLLECTION,SMC_COLLECTION,LOGIN_COLLECTION,INPUT_COLLECTION,PLAIN_COLLECTION,VOODOO_COLLECTION,PAD_COLLECTION,POINTER_COLLECTION,MOUSE_COLLECTION,ACCOUNT_COLLECTION,HOME_COLLECTION,GPU_COLLECTION,SCROLL_COLLECTION,SHUTDOWN_COLLECTION,BEAT_COLLECTION,MESA_COLLECTION,VULKAN_COLLECTION,METAL_COLLECTION,PIPE_COLLECTION,DESK_COLLECTION,CURSOR_COLLECTION,FAST_COLLECTION,FLIP_COLLECTION,COLOR_COLLECTION,STEPS_COLLECTION,GIVEN_COLLECTION,LAYER_COLLECTION,SIDE_COLLECTION,CHECKED_COLLECTION,WIRELESS_COLLECTION,HEARD_COLLECTION,JOIN_COLLECTION,ABSENT_COLLECTION,LAYOUT_COLLECTION,ERIC_COLLECTION,ALLOW_COLLECTION,LIGHT_COLLECTION,KERNEL_COLLECTION),
            'The Micron collection checksum differs. Installation cancelled.')
    staged=PROJECT/'private/confirmed-surveys'
    data=(staged/KERNEL_COLLECTION/'FLAT.BIN').read_bytes()
    require(digest(data)==KERNEL_COLLECTION,'Staged driver bundle checksum mismatch.')
    restoring=current==KERNEL_ENTRY and bundle==KERNEL_COLLECTION
    expected=KERNEL_CHECK if restoring else KERNEL_ENTRY
    blob=(staged/expected/'BOOTX64.EFI').read_bytes()
    require(digest(blob)==expected,'Staged Micron EFI checksum mismatch.')
    target='512 GB Micron USB, serial ending 006D, partition BLADEEFI. Back up its EFI folder to this laptop and replace only '
    if restoring:
        details=target+('EFI/BOOT/BOOTX64.EFI.\n\nThe new kernel is already installed. This switches to the '
                        'partition check, which returns to firmware after 30 seconds.')
        action='Switch to partition check'
    else:
        details=target+('EFI/BOOT/BOOTX64.EFI and EFI/BLADE27/FLAT.BIN.\n\nThis installs the macOS desktop test. It starts by itself '
                        'three seconds after you choose the Micron at F12; any key cancels. It detaches the Arch NVMe until the laptop is turned off. macOS then starts '
                        'and writes to its own partition on the Micron. Apple\'s program signature checks are off in this test.')
        action='Install macOS desktop test'
    if not dialog(details,True,action):return

    def recheck():
        guard(root)
    recheck()
    require(digest(dest.read_bytes())==current and digest(flat.read_bytes())==bundle,
            'The EFI files changed. Installation cancelled.')
    result=deploy(root,PROJECT/'private/efi-backups',blob,recheck,expected,current)
    if bundle!=KERNEL_COLLECTION:
        replace_collection(flat,data,recheck)
        result+='\n\nDriver bundle replaced and verified.'
    guard(root)
    command('/usr/bin/udisksctl','unmount','-b',str(link))
    guard(None)
    if not restoring:
        result+=('\n\nAt your next F12 boot, select the Micron. macOS starts after 3 seconds, any key cancels. White text should scroll '
                 'within seconds. If it says PHOTOGRAPH THIS SCREEN, take the photo. Then wait up to 10 minutes for the '
                 'login screen and photograph whatever is shown. Hold the power button to turn off.')
    dialog(result)

def main():
    import gi
    gi.require_version('Gtk','3.0')
    from gi.repository import Gtk
    def dialog(message,ask=False,button='Back up and install'):
        d=Gtk.MessageDialog(text='Blade Native 27 — EFI diagnostic',
            message_type=Gtk.MessageType.QUESTION if ask else Gtk.MessageType.INFO,
            buttons=Gtk.ButtonsType.NONE if ask else Gtk.ButtonsType.OK)
        d.format_secondary_text(message)
        if ask:
            d.add_button('Cancel',Gtk.ResponseType.CANCEL)
            d.add_button(button,Gtk.ResponseType.OK)
            d.set_default_response(Gtk.ResponseType.CANCEL)
        result=d.run()
        d.destroy()
        return result==Gtk.ResponseType.OK
    try:
        os.umask(0o077)
        require(os.geteuid()!=0,'Run this launcher as your normal desktop user.')
        import sys
        if sys.argv[1:]==['--micron-entry']:
            return install_micron_entry(*identify(require_system=True),dialog)
        blob=SOURCE.read_bytes()
        require(digest(blob)==EXPECTED,'Diagnostic checksum mismatch.')
        link,root=identify()
        if sys.argv[1:]==['--micron-check']:
            return dialog('This check has passed and belongs to the previous kernel. Use Install Blade APFS Entry Test.')
        if sys.argv[1:]==['--isolate']:return install_staging(link,root,dialog,isolate=True)
        if sys.argv[1:]==['--reserve']:return install_staging(link,root,dialog,reserve=True)
        if sys.argv[1:]==['--pci']:return install_staging(link,root,dialog,pci=True)
        if sys.argv[1:]==['--mapping']:return install_staging(link,root,dialog,mapping=True)
        if sys.argv[1:]==['--staging']:return install_staging(link,root,dialog)
        if sys.argv[1:]==['--repair']:return repair(link,root,dialog)
        if root and os.statvfs(root).f_flag & os.ST_RDONLY:
            return dialog('BLADEEFI is read-only. Close this window and open Repair Blade EFI on the desktop.')
        if not dialog('512 GB Micron USB drive • BLADEEFI • 1 GiB FAT32\n\nMount if needed, back up the existing EFI folder locally and install the 30-second BLADE 27 diagnostic at EFI/BOOT/BOOTX64.EFI. This replaces that file if present. Restore it from the backup to undo the change.\n\nNo formatting, macOS installation or reboot.',True):return
        if root is None:
            require(identify()==(link,None),'Drive changed. Please try again.')
            command('/usr/bin/udisksctl','mount','-b',str(link))
            _,root=identify()
        require(root is not None,'Open BLADEEFI in the file manager and try again.')
        def recheck():
            require(identify()==(link,root),'The mount or device changed. Stopping.')
        recheck()
        require(not os.statvfs(root).f_flag & os.ST_RDONLY,'Read-only volume. Open Repair Blade EFI on the desktop.')
        dialog(deploy(root,PROJECT/'private/efi-backups',blob,recheck)+'\n\nAt the next F12 boot, select the Micron USB SSD. Look for BLADE 27 for 30 seconds. Press Esc to return.')
    except subprocess.CalledProcessError as e:
        dialog('Could not access the drive. Open BLADEEFI in your file manager and try again.\n'+e.output)
    except Exception as e:
        dialog('Stopped. '+str(e)+'\n\nCheck private/efi-backups in the project if a backup was created.')

if __name__=='__main__':main()
