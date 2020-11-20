#!/bin/bash

function usage() {
/bin/cat 2>&1 <<"EOF"
     
Usage: ./add_src_instrumentation.sh [OPTIONS] <bench>

    adds source code instrumentation
    invokes LLVM libtool false-sharing-detect to inject calls to Raptor runtime. 
    invoked on CUDA source and main.cc
    expects to find *.raptor files in src directory  

Options: 
   <bench>           a Hetero-Mark benchmark name 

   --help           print this help message
   -v, --verbose    print diagnostic messages

EOF
	exit 1
}

if [ $# -lt 1 ] || [ $1 = "--help" ]; then
	usage
fi

while [ $# -gt 0 ]; do
  arg="$1"
  case $arg in
    -h|--help)
      usage 
			;;
    -v|--verbose)
      verbose=true 
			;;
    *)
			if [ $# -eq 1 ]; then 
				bench=$arg
			else
				echo "Unknown option:" $key
				exit 0
			fi
			;;
  esac
  shift
done

[ "$bench" ] || { echo "No benchmark specified. Exiting..."; exit 0; }

SRC_PATH=${HOME}/hm/src/${bench}
LLVM_PATH=$HOME/llvm/bin
srcs="${SRC_PATH}/cuda/*.cu.raptor ${SRC_PATH}/cuda/main.cc.raptor"

for f in $srcs; do
	[ -e $f ] || { echo "file not found $f"; exit 0; }
	if [ $verbose ]; then 
			echo $f
	fi

	file_name=`echo $f | awk -F ".raptor" '{print $1}'`
	ext=`echo ${file_name} | awk -F "." '{print $NF}'`
	cp $f ${file_name}

	if [ $ext == "cu" ]; then 
			if [ $verbose ]; then 
				echo "${LLVM_PATH}/false-sharing-detect ${file_name} -- -I$HOME/hm --cuda-gpu-arch=sm_61 -pthread  -std=c++11 2> tmp"
			fi
			${LLVM_PATH}/false-sharing-detect ${file_name} -- -I$HOME/hm --cuda-gpu-arch=sm_61 -pthread  -std=c++11 2> tmp
	else
			if [ $verbose ]; then 
				echo "${LLVM_PATH}/false-sharing-detect ${file_name} -- -I$HOME/hm  -I/usr/local/cuda/include -w -pthread -std=c++11 2> tmp"
			fi
			${LLVM_PATH}/false-sharing-detect ${file_name} -- -I$HOME/hm  -I/usr/local/cuda/include -w -pthread -std=c++11 2> tmp
	fi
	mv tmp ${file_name}
done
