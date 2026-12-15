# Unofficial tools for Disgaea PC

## Builds

Please make a backup of your files before using the tools!

You can download the latest version of the tools here:


# Newest version
* **[Version v1.2.5 beta](https://www.dropbox.com/scl/fi/u1pf8hu4q85m0rnsl0a0h/Disgaea-Tools-v1.2.5-beta.zip?rlkey=oicwfpp6lefz41fjm51seqdjg&dl=0)**

[Last change log](https://github.com/ProgSys/pg_disatools/blob/master/changelog.txt):
```
===  28.10.2026 - v1.2.1  ===
 * DisaReverseEngineering v4.4.8 beta
    - The (progress/hp/exp) bars can now be styled
 * DisaFileManager v0.7.1 beta
    - Fixed a crash when reasin invalid .sh file
 * pg_engine
    - Apps now sleep when there is now events to process
===  09.11.2026 - v1.2.2  ===
 * pg_engine
    - Executables should now launch with dedicated GPU instead of the integrated one
    - An error will be displayed if Open GL version is below 4.5
===  11.12.2026 - v1.2.3  ===
  * DisaFileManager v0.7.3 beta
    - Fixed saving when opening a folder that was edited 
´===  13.12.2026 - v1.2.4  ===
 * pg_engine
    - Updated to C++23
    - Fixed UTF-8 handling in text fields
    - Fixed icon rendering    
 * DisaDataEditor v0.1.2 beta
    - Added CSV import
    - Changed font to the Disa font to better support game specific glyphs
 * DisaReverseEngineering v5.0.0 beta
    - AddCharacter (ac) command can now add custom mod characters, no longer overwrites units when the party is full and the mentor argument works again
    - Mods replacing an original skill/magic now really replace it
    - Mod characters using an original face now display it correctly
	- Mods can load there own WISH.DAT file. See wiki for more info.
    - Breaking: some character JSON keys were renamed (e.g. "stats" is now "itemAptitude"), old keys are no longer read
===  15.12.2026 - v1.2.5  ===
 * DisaReverseEngineering v5.1.0 beta
    - Fixed soft lock in certain skill/magic
	- Added ability to add healer exp
```

## Content

#### Disa PC File Manager

This gui application allows you to extract and insert files into Disgaea PC .DAT and .MPP files.
Note that the position of most files in .DAT are hardcoded, deleting files could break the file order and so the archive itself.

![gui image](https://github.com/ProgSys/pg_disatools/blob/master/preview/DisaFileManager_v0.7.0.png)

#### Disa Map Editor

[Disa Map Editor](https://github.com/ProgSys/pg_disatools/wiki/Map-Editor) allows you to not only modify existing maps but also create brand-new ones to share with others. 
To achieve this, a custom "Campaigns" menu has been seamlessly added to the game through partial reverse engineering.

![gui image](https://raw.githubusercontent.com/ProgSys/pg_disatools/master/preview/Map_Editor_v0.2.9_preview.png)

#### Sprite Sheet Editor

This tool lets you view and edit sprite sheets, and you can easily export them back to the original game format.

Keep in mind that if your edited data becomes too large, the game might not load correctly. However, you **can expand** the allocated space using the File Manager.

As always, the App isn't perfect, so if you encounter any issues, I would greatly appreciate your feedback!

![gui image](https://raw.githubusercontent.com/ProgSys/pg_disatools/master/preview/Sprite_Sheet_Editor.png)

#### Data Editor

This tool allows you to edit some .DAT files.
The file formats are not hardcoded you can easily edit them or add new formats.
You can find the definition files at `resources/dataFiles`.

Base supported files:

* [DUNGEON.DAT](https://github.com/ProgSys/pg_disatools/wiki/DUNGEON.DAT) - Contains all maps, that can appear in the menu of the teleport lady. 
* [HOSPITAL.DAT](https://github.com/ProgSys/pg_disatools/wiki/HOSPITAL.DAT) - Contains the conditions you need to achieve to get the rewards from the hospital. 
* [CHAR_C.DAT](https://github.com/ProgSys/pg_disatools/wiki/CHAR.DAT) - Contains all the characters and their attributes. 
* CHAR_C -  Like CHAR just used unicode strings.
* CHAR_K -  Like CHAR just used unicode strings.
* [WISH.DAT](https://github.com/ProgSys/pg_disatools/wiki/Dark-Assembly-bills) - Dark Assembly bills
* MUSICSHOP - Contains all the music you can buy.
* MAGIC - Contains all the spells and their attributes.
* HABIT - Contains job titles and their attributes.
* CHARHELP - Contains descriptions of all characters.

![gui image](https://raw.githubusercontent.com/ProgSys/pg_disatools/master/preview/DisaDataEditor_v0.1.0.png)


#### TX2 Editor

This tool allows you to open, view, convert and export TX2 images.

![gui image](https://github.com/ProgSys/pg_disatools/blob/master/preview/DisaTx2Editor_v0.1.0.png)

### Older versions:
* [Version v0.3.0 alpha](https://www.dropbox.com/s/yraau190k8xia0i/Disgaea%20Tools%20v0.3%20alpha.zip?dl=0)
* [Version v0.4.0 alpha](https://www.dropbox.com/s/8epdstlt7e2v0w1/Disgaea%20Tools%20v0.4%20alpha.zip?dl=0)
* [Version v0.5.0 alpha](https://www.dropbox.com/s/6iuq1wh5x16jhpy/Disgaea%20Tools%20v0.5.0%20alpha.zip?dl=0)
* [Version v0.6.1 alpha](https://www.dropbox.com/s/ujg62ajrh8l86ss/Disgaea%20Tools%20v0.6.1%20alpha.zip?dl=0)
* [Version v0.6.7 alpha](https://www.dropbox.com/s/2lgtov7n53ychaa/Disgaea%20Tools%20v0.6.7%20alpha.zip?dl=0)
* [Version v0.6.8 alpha](https://www.dropbox.com/s/k7s9hjm6igsrq1r/Disgaea%20Tools%20v0.6.8%20alpha.zip?dl=0)
* [Version v0.7.2 alpha](https://www.dropbox.com/s/hc8bp3sat5wo1iz/Disgaea%20Tools%20v0.7.2%20alpha.zip?dl=0)
* [Version v0.7.9 alpha](https://www.dropbox.com/s/zxbocw141h5k4nx/Disgaea%20Tools%20v0.7.9%20alpha.zip?dl=0)
* [Version v0.8.3 alpha](https://www.dropbox.com/s/8jzpcqloz04n7h3/Disgaea%20Tools%20v0.8.3%20alpha.zip?dl=0)
* [Version v0.8.5 alpha](https://www.dropbox.com/s/l1tfcnrbqire384/Disgaea%20Tools%20v0.8.5%20alpha.zip?dl=0)
* [Version v0.8.7 alpha](https://www.dropbox.com/s/l1tfcnrbqire384/Disgaea%20Tools%20v0.8.7%20alpha.zip?dl=0)
* [Version v0.8.9 alpha](https://www.dropbox.com/s/dhy0bwv35wu5gnm/Disgaea%20Tools%20v0.8.9%20alpha.zip?dl=0)
* [Version v0.9.0 alpha](https://www.dropbox.com/s/ufcerz9cm2lcqi7/Disgaea%20Tools%20v0.9.0%20alpha.zip?dl=0)
* [Version v0.9.2 alpha](https://www.dropbox.com/s/l4fsbvxp3vry0ei/Disgaea%20Tools%20v0.9.2%20alpha.zip?dl=0)
* [Version v0.9.4 alpha](https://www.dropbox.com/s/9gz829c4eh2yf23/Disgaea%20Tools%20v0.9.4%20alpha.zip?dl=0)
* [Version v0.9.8 alpha](https://www.dropbox.com/scl/fi/b9hr5rtc42rp9x7ggtbvu/Disgaea-Tools-v0.9.8-alpha.zip?rlkey=tsu3fgzowyickizq1fzyqe5m3&dl=0)
* [Version v1.0.0 alpha](https://www.dropbox.com/scl/fi/ndlkk49s16b2mb2vjbw2g/Disgaea-Tools-v1.0.0-alpha.zip?rlkey=fqpdx69tru4v9dvmvcnmppnf0&dl=0)
* [Version v1.0.1 alpha](https://www.dropbox.com/scl/fi/1j0ndx9r5myiksbdxygpd/Disgaea-Tools-v1.0.1-alpha.zip?rlkey=5qgksppysog8owe7y6r6u5893&dl=0)
* [Version v1.0.2 alpha](https://www.dropbox.com/scl/fi/l0h4fjgcx4qp2kdnf0rog/Disgaea-Tools-v1.0.2-alpha.zip?rlkey=rj66s7ehzcprqnxsj1lkn7bsd&dl=0)
* [Version v1.0.5 alpha](https://www.dropbox.com/scl/fi/zg0t1gk6lk7rc58wjsrfo/Disgaea-Tools-v1.0.5-alpha.zip?rlkey=towf71mk682dg4zxq6xsou6bz&dl=0)
* [Version v1.0.6 alpha](https://www.dropbox.com/scl/fi/feh0yqdqg4vrs5p885nej/Disgaea-Tools-v1.0.6-alpha.zip?rlkey=l1e4aghzwi78sasgbblxxdnbp&dl=0)
* [Version v1.0.7 alpha](https://www.dropbox.com/scl/fi/9ta6s49vpelchnfml4f1k/Disgaea-Tools-v1.0.7-alpha.zip?rlkey=xt93bageykcldlbiclp2efphu&dl=0)
* [Version v1.0.8 alpha](https://www.dropbox.com/scl/fi/wynb5gtmqyb397iw515yj/Disgaea-Tools-v1.0.8-alpha.zip?rlkey=lpsdggr08lq8dncotyld6jf9h&dl=0)
* [Version v1.2.0 beta](https://www.dropbox.com/scl/fi/mjoxbsaqxn1jhi3lymdx0/Disgaea-Tools-v1.2.0-beta.zip?rlkey=w6sl2isg6esjblgwlduws1tfb&dl=0)
* [Version v1.2.1 beta](https://www.dropbox.com/scl/fi/rzfp0ov9psbf18y1xnm2z/Disgaea-Tools-v1.2.1-beta.zip?rlkey=zxmof1a9b54kr077vuaa533ea&dl=0)
* [Version v1.2.2 beta](https://www.dropbox.com/scl/fi/dyk7jbepsl24m3xmvt4pe/Disgaea-Tools-v1.2.2-beta.zip?rlkey=dhbdasr9yvgu76ks3v0vzv8j4&dl=0)
* [Version v1.2.3 beta](https://www.dropbox.com/scl/fi/6ll242z1y40g1fa792mq8/Disgaea-Tools-v1.2.3-beta.zip?rlkey=53oa6s9nfrd7dpjnodlgjzugv&dl=0)
* [Version v1.2.4 beta](https://www.dropbox.com/scl/fi/r7a6fdgcr3tdtnbye9lfu/Disgaea-Tools-v1.2.4-beta.zip?rlkey=alp74nruo8i9yua64m2rjd7pz&dl=0)
---

# Disclaimer && License
This tools are unofficial and they are not perfect and may have errors. I do not work for Nippon Ichi Software, Inc. or NIS America, Inc. . 

## QT projects
All the QT projects (whith use the Qt Librarys), require the GNU LESSER GENERAL PUBLIC LICENSE.
The source code of these projects are located in the folder 'src'

### GNU Lesser General Public License (LGPL)

	Copyright (C) 2026  ProgSys

	This program is free software: you can redistribute it and/or modify
	it under the terms of the GNU Lesser General Public License as published by
	the Free Software Foundation, version 3 of the License.

	This program is distributed in the hope that it will be useful,
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU Lesser General Public License for more details.

	You should have received a copy of the GNU Lesser General Public License
	along with this program.  If not, see http://doc.qt.io/qt-5/lgpl.html
	or http://www.gnu.org/licenses/
