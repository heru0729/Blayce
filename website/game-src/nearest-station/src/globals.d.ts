declare module "*.css";
declare module "*.webp" {
  const src: string;
  export default src;
}
declare module "*.json" {
  const value: unknown;
  export default value;
}
