import sys
import re

def c_escape_string(s):
	escape_map = {
		'\a': r'\a',
		'\b': r'\b',
		'\t': r'\t',
		'\n': r'\n',
		'\v': r'\v',
		'\f': r'\f',
		'\r': r'\r',
		'"' : r'\"',
		'\\': r'\\',
	}
	return '"' + ''.join(
	        escape_map[c] if c in escape_map else
	        f'\\{ord(c):03o}' if ord(c) <= 31 or ord(c) == 127 else c
	        for c in s
	    ) + '"'

def strip_stuff(s):
	return re.sub(r'[ \t\n]+',' ',re.sub(r'(?m)[ \t]*--.*\n?','',s))

def process_file(input_path,output_path):
	with open(input_path,'rb') as f_in:
		x = f_in.read()
	with open(output_path,'wb') as f_out:
		f_out.write(c_escape_string(strip_stuff(x.decode('latin-1'))).encode('latin-1'))

if __name__ == "__main__":
	process_file(sys.argv[1],sys.argv[2])
