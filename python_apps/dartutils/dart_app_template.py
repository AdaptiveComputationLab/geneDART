import argparse
import logging

def ParseArgs():
    Desc = '''Placeholder Description'''
    Parser = argparse.ArgumentParser(description=Desc)
    Args = Parser.parse_args()
    return Args

def SetupLogging():
    logging.basicConfig(level = logging.INFO, format = '%(asctime)s - %(levelname)s - %(message)s')

def main():
    SetupLogging()
    Args = ParseArgs()
    logging.info("geneDART python app template")

if __name__ == "__main__":
    main()
