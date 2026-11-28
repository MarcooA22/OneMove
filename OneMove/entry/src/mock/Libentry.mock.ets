const NativeMock: Record<string, Object> = {
  'add': (a: number, b: number) => {
    return a + b;
  },
  'runModelSelfTest': (resourceManager: object, rawfilePath: string) => {
    return 'mock: ' + rawfilePath;
  },
};

export default NativeMock;
