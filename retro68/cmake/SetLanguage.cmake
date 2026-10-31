# Sets "Language = N" in the bundle's Config/MiscData1.cfg (cmake -P).
file(READ "${FILE}" content)
string(REGEX REPLACE "(Language[ \t]*=[ \t]*)[0-9]+" "\\1${LANGUAGE}" content "${content}")
file(WRITE "${FILE}" "${content}")
