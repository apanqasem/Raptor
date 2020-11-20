#!/bin/bash

function usage() {
/bin/cat 2>&1 <<"EOF"
     
Usage: ./raptor.sh [ OPTIONS ]

   Raptor driver script 

Options: 
   --help    print this help message

Optionss with values:

   -b <bench>      <bench> is a Hetero-Mark benchmark name 
   
Examples:

   ./raptor.sh -b bs   // run raptor on bs (Blackscholes)  

EOF
	exit 1
}

if [ "$1" = "--help" ]; then
	usage
fi

while [ $# -gt 0 ]; do
  key="$1"
  case $key in
    -b|--bench)
      bench="$2"
      shift 
			;;
    *)
			echo "Unknown option:" $key
			exit 0
			;;
  esac
  shift
done

[ "$bench" ] || { echo "No benchmark specified. Exiting..."; exit 0; }

[ `which umap` ] || { echo "umap not in path. Exiting ..."; exit 0; }

HM_BUILD_PATH=${HOME}/hm/build/managed/src/${bench}/cuda

#
# Extract program-defined function names for call-graph generation
#
[ -x extract_func_names.sh ] || { echo "did not find extract_func_names.sh"; exit 0; }
./extract_func_names.sh ${bench}

[ -r ${bench}_functions.in ] || { echo "failed to extract function names from source"; exit 0; }
cp ${bench}_functions.in functions.in

#
# Generate call graph
#
[ -x gen_call_graph.sh ] || { echo "did not find gen_call_graph.sh"; exit 0; }
./gen_call_graph ${bench}
[ -r cg.out ] || { echo "failed to generate call graph"; exit 0; }
[ -r instrument_funcs.out ] || { echo "failed to generate list of functions to be instrumented"; exit 0; }
cp cg.out ${bench}_cg.out
cp instrument_funcs.out ${bench}_instrument_funcs.out

#
# Instrument source with calls to Raptor runtime
#

[ -x add_src_instrumentation.sh ] || { echo "did not find add_src_instrumentation.sh"; exit 0; }
./add_src_instrumentation.sh ${bench}

#
# Build executable and link to Raptor runtime
# 
pushd ${HM_BUILD_PATH}
make
pushd

#
# Collect CPU memory trace and generate UM map
#

[ -x gen_trace_and_map.sh ] || { echo "did not find gen_trace_and_map.sh"; exit 0; }
./gen_trace_and_map.sh ${bench}

#
# Analyze UM map and memory trace and generate False Sharing report
umap


