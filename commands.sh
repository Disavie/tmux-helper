#!/usr/bin/sh

#list sessions
tmux list-sessions -F "\
#{?session_attached,[attached]: ,}#{session_name},\
#{session_windows} active windows,\
session path: #{session_path},\
(Created:#{t:session_created},\
most recent activity: #{t:session_activity})\
id: #{session_id})\
name: #{window_name}\
"

