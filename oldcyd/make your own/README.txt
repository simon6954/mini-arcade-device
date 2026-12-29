Make your own game for the old CYD.
1. Copy the SampleGame folder and rename both the folder and the .ino file to the same new name (no spaces).
2. Change the game in the .ino file. The other five files stay as they are.
3. In Arduino IDE: Board ESP32 Dev Module, Partition Scheme Minimal SPIFFS (1.9MB APP with OTA).
4. Sketch, Export Compiled Binary. Take the .bin that does NOT say bootloader or partitions.
5. Give the .bin to Simon. Put it in the oldcyd/games folder of the repository and it shows up in the arcade.
