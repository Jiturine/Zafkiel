namespace Zafkiel
{
    /// <summary>
    /// Base class for scripts attached to an Entity.
    /// A Script is not an Entity, but forwards the common Entity API so gameplay
    /// code does not need to repeatedly go through an Owner property.
    /// </summary>
    public abstract class Script
    {
        protected Script() { }

        internal Script(ulong entityUUID)
        {
            Entity = new Entity(entityUUID);
        }

        public Entity Entity { get; private set; }
        public ulong UUID => Entity.UUID;

        public bool HasComponent<T>() where T : Component, new()
        {
            return Entity.HasComponent<T>();
        }

        public T GetComponent<T>() where T : Component, new()
        {
            return Entity.GetComponent<T>();
        }

        public bool HasScript<T>() where T : Script
        {
            return Entity.HasScript<T>();
        }

        public T GetScript<T>() where T : Script
        {
            return Entity.GetScript<T>();
        }

        public Vector3 Position
        {
            get => Entity.Position;
            set => Entity.Position = value;
        }

        public Quaternion Rotation
        {
            get => Entity.Rotation;
            set => Entity.Rotation = value;
        }

        public Vector3 Scale
        {
            get => Entity.Scale;
            set => Entity.Scale = value;
        }
    }
}
