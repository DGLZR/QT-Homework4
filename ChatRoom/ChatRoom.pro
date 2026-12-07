TEMPLATE = subdirs
SUBDIRS += shared server client
shared.file = shared/shared.pro
server.file = server/server.pro
client.file = client/client.pro
client.depends = shared
server.depends = shared
