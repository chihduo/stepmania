// Command pack packages a clean, smoke-tested Windows portable staging tree.
package main

import (
	"flag"
	"log"

	"github.com/chihduo/stepmania/Utils/Updater"
)

func main() {
	dir := flag.String("root", "", "clean staging directory")
	out := flag.String("out", "", "release asset directory outside the staging directory")
	version := flag.String("build", "", "workflow run.attempt")
	commit := flag.String("commit", "", "commit SHA")
	base := flag.String("base", "", "previous manifest path, latest for GitHub, or empty for full only")
	flag.Parse()
	if *dir == "" || *out == "" {
		log.Fatal("both -root and -out are required")
	}
	if err := updater.Package(*dir, *out, *version, *commit, *base); err != nil {
		log.Fatal(err)
	}
}
